#pragma once
#include <cstddef>
#include <cstdint>
// Stand-in for the touch controller: six registers from 0x01.
struct FakeWire {
    uint8_t registers[6] = {};
    int next = 0;
    bool begin(int, int, int) { return true; }
    void setTimeOut(int) {}
    void beginTransmission(int) { next = 0; }
    void write(int) {}
    int endTransmission(bool) { return 0; }
    size_t requestFrom(int, size_t n) { return n; }
    int read() { return registers[next++]; }
};
inline FakeWire Wire;
