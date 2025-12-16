// Simple ICM-20948 IMU interface abstraction.
#pragma once

#include <Arduino.h>

// Initialize IMU over I2C. Returns true on success.
bool initIMU();

// Read accelerometer (g) and gyroscope (dps) values.
// Adjust scaling inside implementation to match configured full-scale ranges.
bool readIMU(float& ax, float& ay, float& az, float& gx, float& gy, float& gz);
