#include "imu.h"

#include <Arduino.h>

// Prefer the real library; fall back to a lightweight stub for IntelliSense if the lib
// is not present locally. PlatformIO will fetch the real Adafruit ICM20948 at build time.
#if __has_include(<Adafruit_ICM20948.h>)
#include <Adafruit_ICM20948.h>
#else
struct sensors_vec_t {
    float x;
    float y;
    float z;
};
struct sensors_event_t {
    sensors_vec_t acceleration;
    sensors_vec_t gyro;
    float temperature;
};
class Adafruit_ICM20948 {
   public:
    bool begin_I2C() { return false; }
    void setAccelRange(int) {}
    void setGyroRange(int) {}
    void setAccelRateDivisor(uint16_t) {}
    void setGyroRateDivisor(uint16_t) {}
    void setMagDataRate(int) {}
    bool getEvent(sensors_event_t*, sensors_event_t*, sensors_event_t*, sensors_event_t*) { return false; }
};
enum {
    ICM20948_ACCEL_RANGE_4_G = 0,
    ICM20948_GYRO_RANGE_500_DPS = 0,
    AK09916_MAG_DATARATE_50_HZ = 0
};
#endif

#if __has_include(<Wire.h>)
#include <Wire.h>
#endif

// ICM-20948 using Adafruit driver over I2C.
static Adafruit_ICM20948 icm;
static bool imuReady = false;

bool initIMU() {
    if (!icm.begin_I2C()) {
#if DEBUG_SERIAL
        Serial.println("IMU init failed: ICM-20948 not found");
#endif
        imuReady = false;
        return false;
    }

    // Configure ranges for general-purpose motion logging.
    icm.setAccelRange(ICM20948_ACCEL_RANGE_4_G);
    icm.setGyroRange(ICM20948_GYRO_RANGE_500_DPS);
    // ~20 Hz output data rate using divisors (1125/(1+55), 1100/(1+54)).
    icm.setAccelRateDivisor(55);
    icm.setGyroRateDivisor(54);
    icm.setMagDataRate(AK09916_MAG_DATARATE_50_HZ);

    imuReady = true;
#if DEBUG_SERIAL
    Serial.println("IMU init OK");
#endif
    return true;
}

bool readIMU(float& ax, float& ay, float& az, float& gx, float& gy, float& gz) {
    if (!imuReady) {
        return false;
    }

    sensors_event_t accel;
    sensors_event_t gyro;
    sensors_event_t temp;
    sensors_event_t mag;
    if (!icm.getEvent(&accel, &gyro, &temp, &mag)) {
        return false;
    }

    // Convert accel from m/s^2 to g.
    constexpr float kG = 9.80665f;
    ax = accel.acceleration.x / kG;
    ay = accel.acceleration.y / kG;
    az = accel.acceleration.z / kG;

    // Convert gyro from rad/s to deg/s.
    constexpr float kRadToDeg = 180.0f / PI;
    gx = gyro.gyro.x * kRadToDeg;
    gy = gyro.gyro.y * kRadToDeg;
    gz = gyro.gyro.z * kRadToDeg;
    return true;
}
