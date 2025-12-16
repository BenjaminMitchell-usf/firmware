// LoRa radio abstraction for sensor node.
#pragma once

#include <Arduino.h>
#include <stddef.h>
#include <stdint.h>

// Initialize LoRa radio with settings from config.h.
bool initLoRa();

// Send a packet (blocking).
bool sendPacket(const uint8_t* data, size_t len);

// Receive a packet (blocking with timeout inside driver). Returns true if data received.
bool receivePacket(uint8_t* buffer, size_t maxLen, size_t& outLen);
