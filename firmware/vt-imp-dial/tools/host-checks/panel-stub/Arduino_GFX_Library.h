#pragma once
#include "Arduino.h"
enum { BEGIN_WRITE, WRITE_C8_D8, WRITE_C8_BYTES, END_WRITE, DELAY };
inline uint32_t clearedAtMs = 0;
struct Arduino_GFX {
    int rotation = 0;
    bool begin(int) { delay(500); return true; }
    void fillScreen(int) { delay(15); clearedAtMs = clockMs; }
    int getRotation() { return rotation; }
    void setRotation(int r) { rotation = r; }
};
struct Arduino_ESP32QSPI { Arduino_ESP32QSPI(int, int, int, int, int, int) {} };
struct Arduino_ST77916 : Arduino_GFX {
    Arduino_ST77916(Arduino_ESP32QSPI*, int, int, bool, int, int, int, int, int, int, const uint8_t*, size_t) {}
};
