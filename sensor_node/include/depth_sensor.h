// MS5837 depth sensor abstraction.
#pragma once

#include <Arduino.h>

// Initialize sensor and calibration.
bool initDepthSensor();

// Read depth in meters and temperature in deg C.
bool readDepth(float& depth_m, float& temp_c);
