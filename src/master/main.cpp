#include "../common/transport/transport.h"

static void requestTask(void*) {
    uint8_t seq = 0;

    for (;;) {
        Packet req{};

        req.id = MASTER_ID;
        req.seq = seq++;
        req.cmd = GET_STATUS;

        bool ok = false;

        for (
            int attempt = 1;
            attempt <= 3 && !ok;
            attempt++
        ) {
            logPacket("MASTER TX", req);

            sendPacket(req);

            uint32_t start = millis();

            while (uint32_t(millis() - start) < 300) {
                Packet resp{};

                if (xQueueReceive(rxQueue, &resp, 1) != pdTRUE) {
                    continue;
                }

                if (
                    resp.id != SLAVE_ID ||
                    resp.seq != req.seq
                ) {
                    Serial.println(
                        "MASTER unexpected ID/SEQ"
                    );

                    continue;
                }

                if (
                    resp.cmd == NACK &&
                    resp.len == 1
                ) {
                    Serial.printf(
                        "MASTER NACK reason=%u\n",
                        resp.payload[0]
                    );

                    break;
                }

                if (
                    resp.cmd != ACK ||
                    resp.len != 4 ||
                    resp.payload[0] != GET_STATUS
                ) {
                    continue;
                }

                uint16_t mm =
                    uint16_t(resp.payload[1]) |
                    (uint16_t(resp.payload[2]) << 8);

                if (mm == 65535) {
                    Serial.println(
                        "MASTER ACK: sensor timeout"
                    );
                } else {
                    Serial.printf(
                        "MASTER ACK SEQ=%u distance=%.1f cm LED=%s\n",
                        resp.seq,
                        mm / 10.0,
                        resp.payload[3] ? "ON" : "OFF"
                    );
                }

                ok = true;

                break;
            }

            if (!ok) {
                Serial.printf(
                    "MASTER no valid ACK, attempt %d/3\n",
                    attempt
                );
            }
        }

        if (!ok) {
            Serial.println(
                "MASTER request failed"
            );
        }

        vTaskDelay(pdMS_TO_TICKS(500));
    }
}

void setup() {
    transportInit();

    Serial.println("MASTER started");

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
            requestTask,
            "request",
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