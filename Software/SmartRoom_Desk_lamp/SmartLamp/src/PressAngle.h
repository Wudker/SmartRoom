#pragma once
#include <stddef.h>
#include <stdint.h>

// Absolute press angle in degrees. The return position stays at 40°.
constexpr uint8_t PRESS_LOW = 41;
constexpr uint8_t PRESS_HIGH = 120;

inline bool parsePressAngle(const uint8_t *payload, size_t size, uint8_t &angle) {
    if (!payload || size < 2 || size > 3 || payload[0] == '0') return false;
    unsigned value = 0;
    for (size_t i = 0; i < size; ++i) {
        if (payload[i] < '0' || payload[i] > '9') return false;
        value = value * 10 + payload[i] - '0';
    }
    if (value < PRESS_LOW || value > PRESS_HIGH) return false;
    angle = static_cast<uint8_t>(value);
    return true;
}
