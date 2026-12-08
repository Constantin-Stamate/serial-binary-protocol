#include "packet.h"

uint8_t checksum(const Packet& p) {
    uint8_t c = p.id ^ p.seq ^ p.cmd ^ p.len;

    for (size_t i = 0; i < p.len && i < MAX_PAYLOAD; i++) {
        c ^= p.payload[i];
    }

    return c;
}

size_t encode(
    const Packet& p,
    uint8_t* out,
    size_t capacity
) {
    if (p.len > MAX_PAYLOAD || capacity < 7u + p.len) {
        return 0;
    }

    out[0] = START_BYTE;
    out[1] = p.id;
    out[2] = p.seq;
    out[3] = p.cmd;
    out[4] = p.len;

    for (size_t i = 0; i < p.len; i++) {
        out[5 + i] = p.payload[i];
    }

    out[5 + p.len] = checksum(p);
    out[6 + p.len] = END_BYTE;

    return 7 + p.len;
}

Result Parser::feed(
    uint8_t b,
    uint32_t now,
    Packet& out
) {
    if (used && uint32_t(now - last) > 100) {
        used = expected = 0;
    }

    last = now;

    if (!used && b != START_BYTE) {
        return Result::Pending;
    }

    bytes[used++] = b;

    if (used == 5) {
        if (bytes[4] > MAX_PAYLOAD) {
            used = expected = 0;

            return Result::Invalid;
        }

        expected = 7 + bytes[4];
    }

    if (!expected || used < expected) {
        return Result::Pending;
    }

    Packet p{};

    p.id = bytes[1];
    p.seq = bytes[2];
    p.cmd = bytes[3];
    p.len = bytes[4];

    for (size_t i = 0; i < p.len; i++) {
        p.payload[i] = bytes[5 + i];
    }

    bool valid =
        bytes[5 + p.len] == checksum(p) &&
        bytes[6 + p.len] == END_BYTE;

    used = expected = 0;

    if (!valid) {
        return Result::Invalid;
    }

    out = p;

    return Result::Valid;
}