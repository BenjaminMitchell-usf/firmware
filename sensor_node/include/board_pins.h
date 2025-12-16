// Pin assignments for the sensor node V0 build (ESP32 driving Wio-E5 via UART).
#pragma once

// I2C pins for IMU and depth sensor.
#define PIN_I2C_SDA 21
#define PIN_I2C_SCL 22

// Status LED.
#define PIN_STATUS_LED 2

// UART connection to Wio-E5 (change if you rewire).
#define PIN_LORA_UART_TX 17
#define PIN_LORA_UART_RX 16

// Optional reset line to Wio-E5 (tie high if unused).
#define PIN_LORA_RESET 4
