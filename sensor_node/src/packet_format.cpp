#include "packet_format.h"

#include <cstddef>
#include <cstring>

void clearPacket(SensorPacket& pkt) {
    std::memset(&pkt, 0, sizeof(SensorPacket));
}

static uint8_t checksumBytes(const uint8_t* data, size_t len) {
    uint8_t cksum = 0;
    for (size_t i = 0; i < len; ++i) {
        cksum ^= data[i];
    }
    return cksum;
}

uint8_t computeChecksum(const SensorPacket& pkt) {
    const uint8_t* bytes = reinterpret_cast<const uint8_t*>(&pkt);
    // Exclude checksum field at end.
    return checksumBytes(bytes, sizeof(SensorPacket) - 1);
}

bool verifyChecksum(const SensorPacket& pkt) {
    return computeChecksum(pkt) == pkt.checksum;
}

void packSensorPacket(SensorPacket& pkt,
                      uint32_t timestamp_ms,
                      float ax,
                      float ay,
                      float az,
                      float gx,
                      float gy,
                      float gz,
                      float depth_m,
                      float temp_c) {
    clearPacket(pkt);
    pkt.timestamp_ms = timestamp_ms;
    // Convert to compact integer representation for LoRa payload efficiency.
    pkt.ax = static_cast<int16_t>(ax * 1000.0f);   // g -> mg
    pkt.ay = static_cast<int16_t>(ay * 1000.0f);
    pkt.az = static_cast<int16_t>(az * 1000.0f);
    // Gyro: store 0.01 dps units to increase usable range.
    pkt.gx = static_cast<int16_t>(gx * 100.0f);    // dps -> centi-dps
    pkt.gy = static_cast<int16_t>(gy * 100.0f);
    pkt.gz = static_cast<int16_t>(gz * 100.0f);
    pkt.depth_cm = static_cast<int16_t>(depth_m * 100.0f);     // m -> cm
    pkt.temp_c_x100 = static_cast<int16_t>(temp_c * 100.0f);   // degC -> centi-deg
    pkt.checksum = computeChecksum(pkt);
}
