#include <Arduino.h>
#include <Wire.h>

#include "board_pins.h"
#include "config.h"
#include "depth_sensor.h"
#include "imu.h"
#include "lora_radio.h"
#include "packet_format.h"

// Mode flags: uncomment exactly one for focused testing.
// #define MODE_I2C_SCAN
// #define MODE_IMU_ONLY
// #define MODE_DEPTH_ONLY
#define MODE_FULL_PACKET

static unsigned long lastSampleMs = 0;
static bool loraReady = false;

static void printCsvHeader() {
#if DEBUG_SERIAL
    Serial.println("t_ms,ax_g,ay_g,az_g,gx_dps,gy_dps,gz_dps,depth_m,temp_c");
#endif
}

static void printCsvLine(uint32_t t_ms,
                         float ax,
                         float ay,
                         float az,
                         float gx,
                         float gy,
                         float gz,
                         float depth_m,
                         float temp_c) {
#if DEBUG_SERIAL
    Serial.print(t_ms);
    Serial.print(',');
    Serial.print(ax, 4);
    Serial.print(',');
    Serial.print(ay, 4);
    Serial.print(',');
    Serial.print(az, 4);
    Serial.print(',');
    Serial.print(gx, 4);
    Serial.print(',');
    Serial.print(gy, 4);
    Serial.print(',');
    Serial.print(gz, 4);
    Serial.print(',');
    Serial.print(depth_m, 3);
    Serial.print(',');
    Serial.println(temp_c, 2);
#endif
}

static void runI2CScan() {
#if DEBUG_SERIAL
    Serial.println("I2C scan start...");
#endif
    byte error, address;
    int nDevices = 0;
    for (address = 1; address < 127; address++) {
        Wire.beginTransmission(address);
        error = Wire.endTransmission();
        if (error == 0) {
            nDevices++;
#if DEBUG_SERIAL
            Serial.print("I2C device found at 0x");
            if (address < 16)
                Serial.print("0");
            Serial.println(address, HEX);
#endif
        }
    }
#if DEBUG_SERIAL
    if (nDevices == 0) {
        Serial.println("No I2C devices found");
    } else {
        Serial.print("Scan done. Devices: ");
        Serial.println(nDevices);
    }
#endif
    delay(2000);
}

void setup() {
#if DEBUG_SERIAL
    Serial.begin(115200);
    while (!Serial) {
    }
    delay(200);
    Serial.println("Sensor Node V0 booting...");
#endif

    pinMode(PIN_STATUS_LED, OUTPUT);
    digitalWrite(PIN_STATUS_LED, LOW);

    Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL);

#ifdef MODE_I2C_SCAN
    Serial.println("Mode: I2C scan");
#else
    if (!initIMU()) {
#if DEBUG_SERIAL
        Serial.println("IMU init failed");
#endif
    }
    if (!initDepthSensor()) {
#if DEBUG_SERIAL
        Serial.println("Depth sensor init failed");
#endif
    }
#endif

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

    printCsvHeader();
    lastSampleMs = millis();
}

void loop() {
#ifdef MODE_I2C_SCAN
    runI2CScan();
    return;
#endif

    const unsigned long intervalMs = static_cast<unsigned long>(1000.0f / SAMPLE_RATE_HZ);
    unsigned long now = millis();
    if (now - lastSampleMs < intervalMs) {
        delay(1);
        return;
    }
    lastSampleMs = now;

    float ax = 0, ay = 0, az = 0;
    float gx = 0, gy = 0, gz = 0;
    float depth_m = 0, temp_c = 0;

#ifdef MODE_DEPTH_ONLY
    readDepth(depth_m, temp_c);
#elif defined(MODE_IMU_ONLY)
    readIMU(ax, ay, az, gx, gy, gz);
#else
    readIMU(ax, ay, az, gx, gy, gz);
    readDepth(depth_m, temp_c);
#endif

    printCsvLine(now, ax, ay, az, gx, gy, gz, depth_m, temp_c);

#ifdef MODE_FULL_PACKET
    if (loraReady) {
        SensorPacket pkt;
        clearPacket(pkt);
        packSensorPacket(pkt, now, ax, ay, az, gx, gy, gz, depth_m, temp_c);
        sendPacket(reinterpret_cast<uint8_t*>(&pkt), sizeof(pkt));
    }
#endif

    digitalWrite(PIN_STATUS_LED, !digitalRead(PIN_STATUS_LED));
}
