// Configuration values for sensor node firmware V0.
#pragma once

#define DEBUG_SERIAL 1
#define SERIAL_BAUD 115200
#define SAMPLE_RATE_HZ 20.0f

// LoRa radio configuration (placeholder values, adjust per region/board).
#define LORA_FREQUENCY_MHZ 915.0f
#define LORA_TX_POWER_DBM 14
#define LORA_SPREADING_FACTOR 7
#define LORA_BANDWIDTH_KHZ 125
#define LORA_CODING_RATE 1  // 1=4/5 per Wio-E5 TEST RFCFG
