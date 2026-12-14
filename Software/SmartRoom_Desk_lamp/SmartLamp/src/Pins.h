#pragma once

#include <Arduino.h>

// GPIO numbers from the original project.
constexpr int Connected_pin = 0;
constexpr int Servo_pin = 1;

// Adjust these values to the position of the lamp's physical button.
constexpr int SERVO_PRESS_ANGLE = 90;
constexpr int SERVO_REST_ANGLE = 40;
constexpr unsigned long SERVO_PRESS_MS = 500;
constexpr unsigned long SERVO_RETURN_MS = 500;

constexpr int SERVO_MIN_US = 500;
constexpr int SERVO_MAX_US = 2400;
