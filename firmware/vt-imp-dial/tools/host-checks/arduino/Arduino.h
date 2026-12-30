#pragma once
// Just enough Arduino for touch_retry.hpp on the build machine. Time and pins
// are driven by the test.
#include <cstdint>
#include <cstdlib>
#define IRAM_ATTR
constexpr int INPUT_PULLUP = 0, OUTPUT = 1, LOW = 0, HIGH = 1, FALLING = 2;
inline uint32_t fakeMs = 0;
inline void (*fakeIrq)() = nullptr;
inline uint32_t millis() { return fakeMs; }
inline void delay(uint32_t ms) { fakeMs += ms; }
inline void pinMode(int, int) {}
inline void digitalWrite(int, int) {}
inline void attachInterrupt(int, void (*isr)(), int) { fakeIrq = isr; }
