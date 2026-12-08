#include <Arduino.h>

#include "../common/protocol/packet.h"
#include "../common/transport/transport.h"
#include "sensor/sensor.h"

static QueueHandle_t txQueue;

static void processTask(void*) {
    Packet last{};

    bool cached = false;

    uint32_t cachedAt = 0;

    bool led = false;

    for (;;) {
        Packet req{};

        if (
            xQueueReceive(
                rxQueue,
                &req,
                portMAX_DELAY
            ) != pdTRUE
        ) {
            continue;
        }

        if (req.id != MASTER_ID) {
            Serial.println("SLAVE wrong ID");

            continue;
        }

        Packet resp{};

        resp.id = SLAVE_ID;
        resp.seq = req.seq;

        if (
            req.cmd != GET_STATUS ||
            req.len != 0
        ) {
            resp.cmd = NACK;
            resp.len = 1;
            resp.payload[0] = 1;

        } else if (
            cached &&
            last.seq == req.seq &&
            uint32_t(millis() - cachedAt) < 1500
        ) {
            resp = last;

            Serial.println(
                "SLAVE duplicate: cached ACK"
            );

        } else {
            uint16_t mm = sensorReadMm();

            led = !led;

            digitalWrite(2, led);

            resp.cmd = ACK;
            resp.len = 4;

            resp.payload[0] = GET_STATUS;
            resp.payload[1] = uint8_t(mm);
            resp.payload[2] = uint8_t(mm >> 8);
            resp.payload[3] = led;

            last = resp;

            cached = true;

            cachedAt = millis();
        }

        if (
            xQueueSend(
                txQueue,
                &resp,
                pdMS_TO_TICKS(50)
            ) != pdTRUE
        ) {
            Serial.println(
                "SLAVE TX FIFO full"
            );
        }
    }
}

static void responseTask(void*) {
    for (;;) {
        Packet p{};

        if (
            xQueueReceive(
                txQueue,
                &p,
                portMAX_DELAY
            ) == pdTRUE
        ) {
            logPacket("SLAVE TX", p);

            sendPacket(p);
        }
    }
}

void setup() {
    transportInit();

    sensorInit();

    pinMode(2, OUTPUT);

    digitalWrite(2, LOW);

    txQueue = xQueueCreate(
        10,
        sizeof(Packet)
    );

    if (!txQueue) {
        abort();
    }

    Serial.println("SLAVE started");

    if (
        xTaskCreate(
            receiveTask,
            "rx",
            4096,
            nullptr,
            2,
            nullptr
        ) != pdPASS ||

        xTaskCreate(
            processTask,
            "process",
            4096,
            nullptr,
            1,
            nullptr
        ) != pdPASS ||

        xTaskCreate(
            responseTask,
            "response",
            4096,
            nullptr,
            1,
            nullptr
        ) != pdPASS
    ) {
        abort();
    }
}

void loop() {
    vTaskDelay(pdMS_TO_TICKS(1000));
}