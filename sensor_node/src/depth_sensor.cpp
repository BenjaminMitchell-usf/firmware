#include "depth_sensor.h"

#include <Arduino.h>

// Prefer the real library; fall back to a tiny stub so IntelliSense stays quiet if the lib
// isn't installed locally. PlatformIO will pull the proper MS5837 library at build time.
#if __has_include(<MS5837.h>)
#include <MS5837.h>
#else
class MS5837 {
   public:
    enum model_t { MS5837_30BA };
    bool init() { return false; }
    void read() {}
    void setModel(model_t) {}
    void setFluidDensity(float) {}
    float pressure() { return 0.0f; }
    float temperature() { return 0.0f; }
};
#endif

#if __has_include(<Wire.h>)
#include <Wire.h>
#endif

// MS5837 driver instance (Blue Robotics library).
static MS5837 depthSensor;
static bool depthReady = false;
static float surfacePressure_mbar = 1013.25f;  // default sea-level fallback.

bool initDepthSensor() {
    if (!depthSensor.init()) {
#if DEBUG_SERIAL
        Serial.println("Depth sensor init failed: MS5837 not found");
#endif
        depthReady = false;
        return false;
    }

    depthSensor.setModel(MS5837::MS5837_30BA);
    depthSensor.setFluidDensity(997.0f);  // freshwater kg/m^3

    // Take an initial reading as zero reference.
    depthSensor.read();
    surfacePressure_mbar = depthSensor.pressure();
    depthReady = true;
#if DEBUG_SERIAL
    Serial.println("Depth sensor init OK");
#endif
    return true;
}

bool readDepth(float& depth_m, float& temp_c) {
    if (!depthReady) {
        return false;
    }
    depthSensor.read();

    // Pressure is in mbar; convert to Pa for manual depth calculation.
    float pressure_mbar = depthSensor.pressure();
    float temp = depthSensor.temperature();
    const float rho = 997.0f;        // kg/m^3
    const float g = 9.80665f;        // m/s^2
    float depth = ((pressure_mbar - surfacePressure_mbar) * 100.0f) / (rho * g);

    depth_m = depth;
    temp_c = temp;
    return true;
}
