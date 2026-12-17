#pragma once
#include <Arduino.h>
#include "Scenes.h"

extern led::Channel shelf, bed;
extern uint8_t breathPeriod;
void leds_init();
void leds_loop();
void setPower(led::Channel &channel, bool enabled);
void setColor(led::Channel &channel, uint32_t color);
void setLevel(led::Channel &channel, uint8_t value);
void setPeriod(uint8_t seconds);
void selectPlaylist(uint8_t index, bool enabled);
void runScene(const led::Command &cmd);
const char *channelOrder(bool isBed);
bool changeOrder(bool isBed, const char *order);
