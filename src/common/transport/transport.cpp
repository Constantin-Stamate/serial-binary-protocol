#include "transport.h"

QueueHandle_t rxQueue = nullptr;

void transportInit() {
    Serial.begin(115200);

    Serial2.begin(
        115200,
        SERIAL_8N1,
        16,
        17
    );

    rxQueue = xQueueCreate(
        10,
        sizeof(Packet)
    );

    if (!rxQueue) {
        abort();
    }
}

void logPacket(
    const char* label,
    const Packet& p
) {
    Serial.printf(
        "%s ID=%02X SEQ=%u CMD=%02X LEN=%u XOR=%02X\n",
        label,
        p.id,
        p.seq,
        p.cmd,
        p.len,
        checksum(p)
    );
}

bool sendPacket(const Packet& p) {
    uint8_t b[MAX_FRAME];

    size_t n = encode(
        p,
        b,
        sizeof(b)
    );

    return n && Serial2.write(b, n) == n;
}

void receiveTask(void*) {
    Parser parser;

    Packet p{};

    for (;;) {
        while (Serial2.available()) {
            int b = Serial2.read();

            if (b < 0) {
                break;
            }

            auto r = parser.feed(
                uint8_t(b),
                millis(),
                p
            );

            if (r == Result::Invalid) {
                Serial.println(
                    "RX invalid frame/checksum"
                );
            }

            if (r == Result::Valid) {
                logPacket("RX valid", p);

                if (xQueueSend(rxQueue, &p, 0) != pdTRUE) {
                    Serial.println(
                        "RX FIFO full: dropped"
                    );
                }
            }
        }

        vTaskDelay(1);
    }
}