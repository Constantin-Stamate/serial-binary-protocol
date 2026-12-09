# Serial Binary Protocol

<table align="center">
  <tr>
    <td align="center">
      <img alt="Wokwi Simulation" src="assets/images/serial-binary-protocol-demo.png" width="500" />
    </td>
  </tr>
</table>

## Overview

Serial Binary Protocol is an embedded application for two ESP32 boards that exchange framed binary
packets over UART using the FreeRTOS real-time operating system. The **master** periodically sends a
`GET_STATUS` request with a sequence number and waits for an acknowledgement. The **slave** validates
the request, reads an HC-SR04 ultrasonic sensor and answers with an `ACK` packet that carries the
measured distance and the state of its status LED. Every frame is delimited by start/end bytes and
protected by an XOR checksum, and lost or invalid answers are handled with timeouts and retries.

## Features

- **Master / Slave UART Communication**: The two boards talk over `Serial2` (RX 16, TX 17) at
  115200 baud, 8N1, with crossed TX/RX lines.
- **Custom Binary Frame Format**: Each frame carries a start byte, sender ID, sequence number,
  command, payload length, payload (0–8 bytes), XOR checksum and an end byte.
- **Byte-by-Byte Parser**: A state-based parser rebuilds frames from the incoming byte stream,
  ignores noise before the start byte, rejects oversized payloads and drops a half-received frame
  after 100 ms of silence.
- **ACK / NACK Handling**: Valid `GET_STATUS` requests are answered with `ACK`; unknown commands or
  requests with a wrong length are answered with `NACK` and a reason code.
- **Timeouts and Retries**: The master waits up to 300 ms for a matching answer and retries up to
  3 times before reporting the request as failed.
- **Duplicate Detection**: If the slave receives the same sequence number again within 1.5 s (for
  example after a lost `ACK`), it resends the cached answer instead of measuring again.
- **FreeRTOS Multitasking**: Reception, processing and transmission run in separate tasks connected
  through 10-element FreeRTOS queues (RX FIFO and TX FIFO).
- **Ultrasonic Distance Sensing**: The slave measures the distance in millimeters with a 30 ms echo
  timeout; a timeout is reported with the special value `65535`.
- **Serial Logging**: Every transmitted and received packet (ID, SEQ, CMD, LEN, XOR) and every error
  is printed on the Serial Monitor.

## Technologies

- **Platform**: ESP32 (ESP32 DevKit V1)
- **Language**: C++ (Arduino Framework)
- **RTOS**: FreeRTOS
- **Communication**: UART
- **Build System**: PlatformIO
- **Simulation**: Wokwi
- **Development Tools**: Visual Studio Code + PlatformIO IDE
- **Version Control**: Git, GitHub

## Project Structure

```
src/
├── common/
│   ├── protocol/
│   │   ├── packet.cpp
│   │   └── packet.h
│   └── transport/
│       ├── transport.cpp
│       └── transport.h
├── master/
│   └── main.cpp
└── slave/
    ├── sensor/
    │   ├── sensor.cpp
    │   └── sensor.h
    └── main.cpp
diagram.json
wokwi.toml
platformio.ini
```

The `common/` folder is compiled into both firmwares, so the master and the slave always share the
same frame format, parser and UART transport. `platformio.ini` defines two environments,
`esp32_master` and `esp32_slave`, each of them building only its own sources.

## Architecture

```
┌─────────────────── MASTER ───────────────────┐            ┌──────────────────────── SLAVE ────────────────────────┐
│                                              │            │                                                       │
│  Request task ──► sendPacket() ──────────────┼── UART ───►│  RX task ──► RX FIFO ──► Process task ◄── HC-SR04     │
│  (prio 1, 500 ms)                            │  115200    │  (prio 2)     (10)       (prio 1)                     │
│      ▲                                       │            │                             │  └──► LED (GPIO 2)      │
│      │                                       │            │                             ▼                         │
│  RX FIFO (10) ◄── RX task (prio 2) ◄─────────┼────────────┤  sendPacket() ◄── Response task ◄── TX FIFO (10)      │
│                                              │            │                   (prio 1)                            │
│  Serial Monitor                              │            │  Serial Monitor                                       │
└──────────────────────────────────────────────┘            └───────────────────────────────────────────────────────┘
```

### Master

| Task | Priority | Period | Role |
|---|---|---|---|
| `rx` | 2 | continuous | Feeds every received byte into the parser and pushes valid packets into the RX FIFO |
| `request` | 1 | 500 ms | Sends `GET_STATUS`, waits for a matching `ACK` / `NACK`, retries and prints the result |

### Slave

| Task | Priority | Period | Role |
|---|---|---|---|
| `rx` | 2 | continuous | Feeds every received byte into the parser and pushes valid packets into the RX FIFO |
| `process` | 1 | on request | Validates the request, reads the sensor, toggles the LED, builds `ACK` / `NACK` and handles duplicates |
| `response` | 1 | on data | Takes packets from the TX FIFO, logs them and sends them over UART |

## Packet Protocol

Each frame has the following layout (7 bytes + payload, maximum 15 bytes):

| Byte | Field | Value | Description |
|---|---|---|---|
| 0 | `START` | `0x02` | Start-of-frame marker (STX) |
| 1 | `ID` | `0x01` / `0x10` | Sender ID: master / slave |
| 2 | `SEQ` | 0–255 | Sequence number, copied by the slave into the answer |
| 3 | `CMD` | see below | Command or response type |
| 4 | `LEN` | 0–8 | Number of payload bytes |
| 5 … 4+LEN | `PAYLOAD` | — | Command data |
| 5+LEN | `CHECKSUM` | XOR | XOR of `ID`, `SEQ`, `CMD`, `LEN` and all payload bytes |
| 6+LEN | `END` | `0x03` | End-of-frame marker (ETX) |

### Commands

| Value | Command | Direction | Payload |
|---|---|---|---|
| `0x01` | `GET_STATUS` | Master → Slave | none (`LEN = 0`) |
| `0x06` | `ACK` | Slave → Master | 4 bytes (see below) |
| `0x15` | `NACK` | Slave → Master | 1 byte: reason code (`1` = unsupported command or invalid length) |

## Pin Mapping

### Master (ESP32)

| Component | Pin | Action |
|---|---|---|
| UART RX (`Serial2`) | 16 | Receives data from the slave TX |
| UART TX (`Serial2`) | 17 | Sends data to the slave RX |

### Slave (ESP32)

| Component | Pin | Action |
|---|---|---|
| UART RX (`Serial2`) | 16 | Receives data from the master TX |
| UART TX (`Serial2`) | 17 | Sends data to the master RX |
| Status LED | 2 | On-board LED, toggled on every new measurement |
| HC-SR04 TRIG | 25 | Trigger pulse (10 µs) |
| HC-SR04 ECHO | 26 | Echo pulse, through a voltage divider |

### Bus and Wiring Notes

- TX and RX are **crossed** between the boards (master 17 → slave 16, slave 17 → master 16),
  together with a **common GND**.
- The HC-SR04 is powered at 5 V, so its ECHO output is lowered to a safe level for the ESP32 with a
  **1 kΩ / 2 kΩ voltage divider**.

## Resources

- [FreeRTOS Documentation](https://www.freertos.org/)
- [Arduino-ESP32 Serial (UART) Documentation](https://docs.espressif.com/projects/arduino-esp32/en/latest/api/serial.html)
- [HC-SR04 Datasheet](https://cdn.sparkfun.com/datasheets/Sensors/Proximity/HCSR04.pdf)

## Installation

To build and run the application, follow these steps:

1. **Clone this repository:**
```bash
git clone https://github.com/Constantin-Stamate/serial-binary-protocol
```

2. **Navigate to the project directory:**
```bash
cd serial-binary-protocol
```

3. **Open the project in VS Code with the PlatformIO extension installed**

4. **Build both firmwares:**
```bash
pio run
```

5. **Run the Wokwi simulation.** `wokwi.toml` loads the master firmware by default. To run the slave
instead, change the paths to the slave build:

```toml
[wokwi]
version = 1
firmware = '.pio/build/esp32_slave/firmware.bin'
elf = '.pio/build/esp32_slave/firmware.elf'
```
Restart the simulation after every build, so it loads the new firmware.

6. **Or upload to real boards** (add `upload_port` and `monitor_port` in `platformio.ini` to match
your system):

```bash
pio run -e esp32_master --target upload
pio run -e esp32_slave --target upload
```

7. **Monitor each board:**

```bash
pio device monitor -e esp32_master
pio device monitor -e esp32_slave
```

8. **Observe the result:** the master prints every request and the received distance, the slave
prints every answer and toggles its LED on each new measurement. Disconnecting a UART line shows the
retry and failure messages.

## Contributors

**Serial Binary Protocol** was developed as part of the Internet of Things laboratory works.

- GitHub: [Constantin-Stamate](https://github.com/Constantin-Stamate)
- Email: constantinstamate.r@gmail.com