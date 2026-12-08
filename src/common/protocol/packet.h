#pragma once

#include <stdint.h>
#include <stddef.h>

constexpr uint8_t START_BYTE = 0x02;
constexpr uint8_t END_BYTE = 0x03;

constexpr uint8_t MASTER_ID = 0x01;
constexpr uint8_t SLAVE_ID = 0x10;

constexpr uint8_t GET_STATUS = 0x01;
constexpr uint8_t ACK = 0x06;
constexpr uint8_t NACK = 0x15;

constexpr size_t MAX_PAYLOAD = 8;
constexpr size_t MAX_FRAME = 15;

struct Packet {
    uint8_t id;
    uint8_t seq;
    uint8_t cmd;
    uint8_t len;
    uint8_t payload[MAX_PAYLOAD];
};

uint8_t checksum(const Packet& p);

size_t encode(
    const Packet& p,
    uint8_t* out,
    size_t capacity
);

enum class Result {
    Pending,
    Valid,
    Invalid
};

class Parser {
    uint8_t bytes[MAX_FRAME]{};

    size_t used = 0;
    size_t expected = 0;

    uint32_t last = 0;

public:
    Result feed(
        uint8_t b,
        uint32_t now,
        Packet& out
    );
};