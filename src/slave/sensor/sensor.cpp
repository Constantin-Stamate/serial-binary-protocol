#include <Arduino.h>

#include "sensor.h"

constexpr int TRIG = 25;
constexpr int ECHO = 26;

void sensorInit() {
    pinMode(TRIG, OUTPUT);

    digitalWrite(TRIG, LOW);

    pinMode(ECHO, INPUT);
}

uint16_t sensorReadMm() {
    digitalWrite(TRIG, LOW);

    delayMicroseconds(2);

    digitalWrite(TRIG, HIGH);

    delayMicroseconds(10);

    digitalWrite(TRIG, LOW);

    unsigned long us = pulseIn(
        ECHO,
        HIGH,
        30000
    );

    return us
        ? uint16_t(us * 0.1715f + 0.5f)
        : 65535;
}