// Shared packet format between sensor node and base station.
#pragma once

#include <stdint.h>

// Sensor packet carries timestamp, motion, and depth/temperature readings.
struct SensorPacket {
    uint32_t timestamp_ms;  // Uptime on sender.
    int16_t ax;
    int16_t ay;
    int16_t az;
    int16_t gx;
    int16_t gy;
    int16_t gz;
    int16_t depth_cm;
    int16_t temp_c_x100;
    uint8_t checksum;
} __attribute__((packed));

void clearPacket(SensorPacket& pkt);
uint8_t computeChecksum(const SensorPacket& pkt);
bool verifyChecksum(const SensorPacket& pkt);
void packSensorPacket(SensorPacket& pkt,
                      uint32_t timestamp_ms,
                      float ax,
                      float ay,
                      float az,
                      float gx,
                      float gy,
                      float gz,
                      float depth_m,
                      float temp_c);
