#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
// Stand-in for the DRV2605: starting an effect stops the one before it, and GO
// clears when the effect ends. Effect lengths are round numbers for the test.
struct FakeMotor {
    uint32_t now = 0, endsAt = 0;
    uint8_t reg = 0, effect = 0, registers[256] = {0xe0};
    int bytes = 0;
    std::string log;  // One letter per effect started; "!" when it cut one off.
    void beginTransmission(int) { bytes = 0; }
    void write(uint8_t v) {
        if (!bytes++) { reg = v; return; }
        registers[reg] = v;
        if (reg != 0x0c) return;
        if (now < endsAt) log += '!';
        endsAt = 0;
        if (!(v & 1)) return;
        effect = registers[4];
        endsAt = now + (effect == 1 ? 30 : effect == 14 ? 250 : 750);
        log += effect == 1 ? 't' : effect == 14 ? 'B' : 'L';
    }
    int endTransmission(bool) { return 0; }
    size_t requestFrom(int, size_t n) { return n; }
    int read() { return reg == 0x0c ? now < endsAt : registers[reg]; }
};
inline FakeMotor Wire;
