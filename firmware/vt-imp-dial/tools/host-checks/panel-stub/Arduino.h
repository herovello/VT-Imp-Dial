#pragma once
// Records the backlight pin against a simulated clock for startup.cpp.
#include <cstddef>
#include <cstdint>
#include <vector>
constexpr int OUTPUT = 1, LOW = 0, HIGH = 1;
struct Light { uint32_t at; int duty; };  // 0-255
inline uint32_t clockMs = 0;
inline bool attachWorks = true, writeWorks = true;
inline std::vector<Light> lights;
inline uint32_t millis() { return clockMs; }
inline void delay(uint32_t ms) { clockMs += ms; }
inline void pinMode(int, int) {}
inline void digitalWrite(int, int level) { lights.push_back({clockMs, level ? 255 : 0}); }
inline bool ledcAttach(int, int, int) { return attachWorks; }
inline bool ledcDetach(int) { return true; }
inline bool ledcWrite(int, uint32_t duty) {
    if (writeWorks) lights.push_back({clockMs, int(duty)});
    return writeWorks;
}
