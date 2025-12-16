#include "lora_radio.h"

#include <Arduino.h>
#include <HardwareSerial.h>
#include <cstddef>
#include <cstdio>
#include <cstring>

#include "board_pins.h"
#include "config.h"

#ifndef DEBUG_LORA
#define DEBUG_LORA DEBUG_SERIAL
#endif

// Wio-E5 modem is driven over UART (Serial2 on ESP32).
static HardwareSerial loraSerial(2);
static bool rxListening = false;

static const unsigned long CMD_TIMEOUT_MS = 1000;
static const unsigned long TX_TIMEOUT_MS = 5000;
static const unsigned long RX_POLL_MS = 50;
static const size_t LINE_BUF_LEN = 640;
static const size_t CMD_BUF_LEN = 640;
static bool serialInitialized = false;
static bool loraInitAttempted = false;
static bool loraInitialized = false;

static void flushInput() {
    while (loraSerial.available()) {
        loraSerial.read();
    }
}

static void debugPrintLine(const char* prefix, const char* line) {
#if DEBUG_LORA
    Serial.print(prefix);
    Serial.println(line);
#else
    (void)prefix;
    (void)line;
#endif
}

// Read a line ending with '\n' into out (null terminated). Returns true when a line is captured.
static bool readLine(char* out, size_t outLen, unsigned long timeoutMs) {
    if (outLen == 0) {
        return false;
    }
    size_t idx = 0;
    unsigned long start = millis();
    while (millis() - start < timeoutMs) {
        while (loraSerial.available()) {
            char c = static_cast<char>(loraSerial.read());
            if (c == '\r') {
                continue;
            }
            if (c == '\n') {
                if (idx == 0) {
                    continue;  // skip blank lines
                }
                out[idx] = '\0';
                return true;
            }
            if (idx + 1 < outLen) {
                out[idx++] = c;
            }
        }
    }
    out[idx] = '\0';
    return false;
}

static void copyLine(char* dst, size_t dstLen, const char* src) {
    if (!dst || dstLen == 0) {
        return;
    }
    std::strncpy(dst, src, dstLen - 1);
    dst[dstLen - 1] = '\0';
}

static bool readLineWithTimeout(char* out, size_t outLen, unsigned long timeoutMs) {
    return readLine(out, outLen, timeoutMs);
}

static bool waitForSubstring(const char* needle1, const char* needle2, unsigned long timeoutMs) {
    if (!needle1 && !needle2) {
        return false;
    }
    char line[LINE_BUF_LEN] = {0};
    unsigned long start = millis();
    while (millis() - start < timeoutMs) {
        unsigned long remaining = timeoutMs - (millis() - start);
        if (!readLineWithTimeout(line, sizeof(line), remaining)) {
            continue;
        }
        debugPrintLine("[LoRa] << ", line);
        if ((needle1 && std::strstr(line, needle1) != nullptr) ||
            (needle2 && std::strstr(line, needle2) != nullptr)) {
            return true;
        }
    }
    return false;
}

static void ensureSerialStarted() {
    if (serialInitialized) {
        return;
    }
    loraSerial.begin(9600, SERIAL_8N1, PIN_LORA_UART_RX, PIN_LORA_UART_TX);
    delay(300);
    flushInput();
    serialInitialized = true;
}

static void sendAT(const char* cmd) {
    if (!cmd) {
        return;
    }
    flushInput();
    debugPrintLine("[LoRa] >> ", cmd);
    loraSerial.print(cmd);
    loraSerial.print("\r\n");
}

// Send an AT command and wait for OK/ERROR.
static bool sendCommand(const char* cmd, char* response, size_t responseLen, unsigned long timeoutMs = CMD_TIMEOUT_MS) {
    flushInput();
    debugPrintLine("[LoRa] >> ", cmd);
    loraSerial.print(cmd);
    loraSerial.print("\r\n");

    char line[LINE_BUF_LEN] = {0};
    unsigned long start = millis();
    while (true) {
        unsigned long now = millis();
        if (now - start >= timeoutMs) {
            break;
        }
        unsigned long remaining = timeoutMs - (now - start);
        if (!readLine(line, sizeof(line), remaining)) {
            break;
        }
        debugPrintLine("[LoRa] << ", line);
        if (std::strcmp(line, "OK") == 0) {
            copyLine(response, responseLen, line);
            return true;
        }
        if (std::strncmp(line, "ERROR", 5) == 0 || std::strncmp(line, "+CME ERROR", 10) == 0) {
            copyLine(response, responseLen, line);
            return false;
        }
        copyLine(response, responseLen, line);
    }
    return false;
}

static bool bytesToHex(const uint8_t* data, size_t len, char* out, size_t outLen) {
    static const char kHexChars[] = "0123456789ABCDEF";
    size_t needed = len * 2 + 1;
    if (needed > outLen) {
        return false;
    }
    size_t idx = 0;
    for (size_t i = 0; i < len; ++i) {
        out[idx++] = kHexChars[(data[i] >> 4) & 0x0F];
        out[idx++] = kHexChars[data[i] & 0x0F];
    }
    out[idx] = '\0';
    return true;
}

static int hexValue(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'A' && c <= 'F') return 10 + (c - 'A');
    if (c >= 'a' && c <= 'f') return 10 + (c - 'a');
    return -1;
}

static char* trimSpaces(char* s) {
    while (*s == ' ' || *s == '\t') {
        ++s;
    }
    size_t len = std::strlen(s);
    while (len > 0 && (s[len - 1] == ' ' || s[len - 1] == '\t')) {
        s[len - 1] = '\0';
        --len;
    }
    return s;
}

static char* stripQuotes(char* s) {
    size_t len = std::strlen(s);
    if (len >= 2 && s[0] == '"' && s[len - 1] == '"') {
        s[len - 1] = '\0';
        return s + 1;
    }
    return s;
}

static bool hexToBytes(const char* hex, uint8_t* buffer, size_t maxLen, size_t& outLen) {
    size_t hexLen = std::strlen(hex);
    if (hexLen == 0 || (hexLen % 2) != 0) {
        return false;
    }
    size_t needed = hexLen / 2;
    if (needed > maxLen) {
        return false;
    }
    outLen = 0;
    for (size_t i = 0; i < hexLen; i += 2) {
        int hi = hexValue(hex[i]);
        int lo = hexValue(hex[i + 1]);
        if (hi < 0 || lo < 0) {
            return false;
        }
        buffer[outLen++] = static_cast<uint8_t>((hi << 4) | lo);
    }
    return true;
}

// Parse RX payload lines. Supports:
//   +TEST: RXLRPKT,...
//   ST: RX "<hexpayload>"
static bool parseRxPacket(const char* line, uint8_t* buffer, size_t maxLen, size_t& outLen) {
    const bool isRxPkt = (std::strstr(line, "RXLRPKT") != nullptr);
    const char* quoteStart = std::strchr(line, '"');
    const char* quoteEnd = quoteStart ? std::strchr(quoteStart + 1, '"') : nullptr;
    const bool hasQuotedPayload = quoteStart && quoteEnd && quoteEnd > quoteStart + 1;

    if (!isRxPkt && !hasQuotedPayload) {
        return false;
    }

    const char* payload = nullptr;
    char temp[LINE_BUF_LEN];

    if (hasQuotedPayload) {
        size_t len = static_cast<size_t>(quoteEnd - quoteStart - 1);
        if (len >= sizeof(temp)) {
            return false;
        }
        std::memcpy(temp, quoteStart + 1, len);
        temp[len] = '\0';
        payload = temp;
    } else {
        const char* lastComma = std::strrchr(line, ',');
        const char* lastColon = std::strrchr(line, ':');
        const char* start = lastComma > lastColon ? lastComma : lastColon;
        if (start && *(start + 1)) {
            payload = start + 1;
        } else {
            const char* tag = std::strstr(line, "RXLRPKT");
            if (tag) {
                payload = tag + std::strlen("RXLRPKT");
            }
        }
        if (!payload) {
            return false;
        }
        copyLine(temp, sizeof(temp), payload);
        payload = trimSpaces(temp);
        payload = stripQuotes(const_cast<char*>(payload));
    }

    return hexToBytes(payload, buffer, maxLen, outLen);
}

static bool enterRxMode() {
    sendAT("AT+TEST=RXLRPKT");
    // Wio-E5 replies with +TEST: RXLRPKT (often no OK), so accept RXLRPKT or OK.
    rxListening = waitForSubstring("RXLRPKT", "OK", CMD_TIMEOUT_MS);
    return rxListening;
}

static bool configureRadio() {
    ensureSerialStarted();

    sendAT("AT");
    if (!waitForSubstring("OK", nullptr, CMD_TIMEOUT_MS)) {
        debugPrintLine("[LoRa] !! ", "No response to AT");
        return false;
    }

    sendAT("AT+MODE=TEST");
    // Accept either explicit OK or the mode echo.
    if (!waitForSubstring("OK", "TEST", CMD_TIMEOUT_MS)) {
        debugPrintLine("[LoRa] !! ", "Failed to enter TEST mode");
        return false;
    }

    // Give the modem a moment to settle into TEST mode before RFCFG.
    delay(150);

    sendAT("AT+TEST=RFCFG,915,SF7,125,8,8,14,ON,OFF,OFF");
    // Wio-E5 responds with +TEST: RFCFG... (often without an OK), so accept RFCFG or OK.
    if (!waitForSubstring("RFCFG", "OK", CMD_TIMEOUT_MS)) {
        debugPrintLine("[LoRa] !! ", "RFCFG failed");
        return false;
    }

    if (!enterRxMode()) {
        debugPrintLine("[LoRa] !! ", "RXLRPKT start failed");
        return false;
    }

    return true;
}

bool initLoRa() {
    if (loraInitAttempted) {
        return loraInitialized;
    }
    loraInitAttempted = true;
    rxListening = false;

    pinMode(PIN_LORA_RESET, OUTPUT);
    digitalWrite(PIN_LORA_RESET, HIGH);
    delay(5);
    digitalWrite(PIN_LORA_RESET, LOW);
    delay(80);
    digitalWrite(PIN_LORA_RESET, HIGH);
    delay(100);

    debugPrintLine("[LoRa] ** ", "LoRa init starting...");
    loraInitialized = configureRadio();
    if (loraInitialized) {
        debugPrintLine("[LoRa] ** ", "LoRa init OK (9600)");
    } else {
        debugPrintLine("[LoRa] !! ", "LoRa init FAILED (no AT response)");
    }
    return loraInitialized;
}

bool sendPacket(const uint8_t* data, size_t len) {
    if (!data || len == 0) {
        return false;
    }

    char hexBuf[CMD_BUF_LEN];
    if (!bytesToHex(data, len, hexBuf, sizeof(hexBuf))) {
        debugPrintLine("[LoRa] !! ", "TX payload too large");
        return false;
    }

    char cmd[CMD_BUF_LEN];
    // TXLRPKT sends hex-encoded payload in P2P mode.
    int written = std::snprintf(cmd, sizeof(cmd), "AT+TEST=TXLRPKT,\"%s\"", hexBuf);
    if (written <= 0 || written >= static_cast<int>(sizeof(cmd))) {
        return false;
    }

    rxListening = false;  // TX command stops RX, re-arm after.
    sendAT(cmd);
    // Wio-E5 reports TX as +TEST: TXLRPKT ... then +TEST: TX DONE (no OK).
    if (!waitForSubstring("TX DONE", "OK", TX_TIMEOUT_MS)) {
        debugPrintLine("[LoRa] !! ", "TX command failed");
        return false;
    }

    enterRxMode();
    return true;
}

bool receivePacket(uint8_t* buffer, size_t maxLen, size_t& outLen) {
    outLen = 0;
    if (!rxListening) {
        enterRxMode();
    }

    char line[LINE_BUF_LEN] = {0};
    unsigned long start = millis();
    while (millis() - start < RX_POLL_MS) {
        unsigned long remaining = RX_POLL_MS - (millis() - start);
        if (!readLine(line, sizeof(line), remaining)) {
            continue;
        }
        debugPrintLine("[LoRa] << ", line);
        size_t parsedLen = 0;
        if (parseRxPacket(line, buffer, maxLen, parsedLen)) {
            outLen = parsedLen;
            return true;
        }
    }
    return false;
}
