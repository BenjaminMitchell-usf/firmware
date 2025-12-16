#include <Arduino.h>
#include <cstring>

#include "board_pins.h"
#include "config.h"
#include "lora_radio.h"
#include "packet_format.h"

// ============================================================================
// MODE SELECTION - Uncomment exactly ONE mode:
// ============================================================================
// MODE_PING_PONG  - LoRa link test. Sends PING on boot, responds to PING with
//                   PONG. Use two boards both in this mode to verify link.
//
// MODE_BRIDGE     - Receives SensorPacket from sensor node, verifies checksum,
//                   prints CSV line. Pair with sensor_node MODE_FULL_PACKET.
// ============================================================================

// #define MODE_PING_PONG
#define MODE_BRIDGE

// Health counters for debugging.
static uint32_t rxPacketCount = 0;
static uint32_t checksumFailCount = 0;
static bool loraReady = false;

static void printCsvHeader() {
#if DEBUG_SERIAL
    Serial.println(
        "+-----------+-----------+-----------+-----------+-----------+-----------+-----------+-----------+-----------+");
    Serial.println(
        "| t_ms      | ax_g      | ay_g      | az_g      | gx_dps    | gy_dps    | gz_dps    | depth_m   | temp_c    |");
    Serial.println(
        "+-----------+-----------+-----------+-----------+-----------+-----------+-----------+-----------+-----------+");
#endif
}

static void printPacket(const SensorPacket& pkt) {
    float ax = pkt.ax / 1000.0f;
    float ay = pkt.ay / 1000.0f;
    float az = pkt.az / 1000.0f;
    // Gyro stored as 0.01 dps units.
    float gx = pkt.gx / 100.0f;
    float gy = pkt.gy / 100.0f;
    float gz = pkt.gz / 100.0f;
    float depth_m = pkt.depth_cm / 100.0f;
    float temp_c = pkt.temp_c_x100 / 100.0f;

#if DEBUG_SERIAL
    // Repeat the header before each row so column meaning stays visible in logs.
    printCsvHeader();
    Serial.printf(
        "| %-9lu | %-9.4f | %-9.4f | %-9.4f | %-9.4f | %-9.4f | %-9.4f | %-9.3f | %-9.2f |\n",
        static_cast<unsigned long>(pkt.timestamp_ms),
        ax,
        ay,
        az,
        gx,
        gy,
        gz,
        depth_m,
        temp_c);
    Serial.println(
        "+-----------+-----------+-----------+-----------+-----------+-----------+-----------+-----------+-----------+");
#endif
}

static void handlePingPong() {
    uint8_t buffer[64];
    size_t len = 0;
    if (receivePacket(buffer, sizeof(buffer), len)) {
        if (len == 4 && buffer[0] == 'P' && buffer[1] == 'I' && buffer[2] == 'N' &&
            buffer[3] == 'G') {
#if DEBUG_SERIAL
            Serial.println("PING received -> PONG");
#endif
            sendPacket(reinterpret_cast<const uint8_t*>("PONG"), 4);
        } else if (len == 4 && buffer[0] == 'P' && buffer[1] == 'O' && buffer[2] == 'N' &&
                   buffer[3] == 'G') {
#if DEBUG_SERIAL
            Serial.println("PONG received <- link OK!");
#endif
        }
    }
}

static void handleBridge() {
    SensorPacket pkt;
    size_t len = 0;
    if (!receivePacket(reinterpret_cast<uint8_t*>(&pkt), sizeof(pkt), len)) {
        return;
    }
    if (len != sizeof(SensorPacket)) {
#if DEBUG_SERIAL
        Serial.print("Unexpected packet size: ");
        Serial.println(len);
#endif
        return;
    }
    rxPacketCount++;
    if (!verifyChecksum(pkt)) {
        checksumFailCount++;
#if DEBUG_SERIAL
        Serial.print("Checksum failed (");
        Serial.print(checksumFailCount);
        Serial.print("/");
        Serial.print(rxPacketCount);
        Serial.println(")");
#endif
        return;
    }
    printPacket(pkt);

#if DEBUG_SERIAL
    // Print RX health every 20 packets.
    if (rxPacketCount % 20 == 0) {
        Serial.print("[RX] packets: ");
        Serial.print(rxPacketCount);
        Serial.print(", checksum fails: ");
        Serial.println(checksumFailCount);
    }
#endif
}

void setup() {
#if DEBUG_SERIAL
    Serial.begin(115200);
    while (!Serial) {
    }
    delay(200);
    Serial.println("Base Station V0 booting...");
#endif
    pinMode(PIN_STATUS_LED, OUTPUT);
    digitalWrite(PIN_STATUS_LED, LOW);

#if DEBUG_SERIAL
    Serial.println("LoRa init starting...");
#endif
    loraReady = initLoRa();
#if DEBUG_SERIAL
    if (loraReady) {
        Serial.println("LoRa init OK (9600)");
    } else {
        Serial.println("LoRa init FAILED (no AT response)");
    }
#endif

#ifdef MODE_PING_PONG
    // Send initial PING to start the handshake.
    Serial.println("Sending initial PING...");
    sendPacket(reinterpret_cast<const uint8_t*>("PING"), 4);
#else
    printCsvHeader();
#endif
}

void loop() {
    if (!loraReady) {
        digitalWrite(PIN_STATUS_LED, !digitalRead(PIN_STATUS_LED));
        delay(50);
        return;
    }
#ifdef MODE_PING_PONG
    handlePingPong();
#else
    handleBridge();
#endif
    digitalWrite(PIN_STATUS_LED, !digitalRead(PIN_STATUS_LED));
    delay(10);
}
