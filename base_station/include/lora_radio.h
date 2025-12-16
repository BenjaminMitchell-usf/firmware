// LoRa radio abstraction for base station.
#pragma once

#include <Arduino.h>
#include <stddef.h>
#include <stdint.h>

bool initLoRa();
bool sendPacket(const uint8_t* data, size_t len);
bool receivePacket(uint8_t* buffer, size_t maxLen, size_t& outLen);
