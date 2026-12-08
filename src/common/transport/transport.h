#pragma once

#include <Arduino.h>
#include "../protocol/packet.h"

#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>

void transportInit();

bool sendPacket(const Packet& p);

void receiveTask(void*);

extern QueueHandle_t rxQueue;

void logPacket(
    const char* label,
    const Packet& p
);