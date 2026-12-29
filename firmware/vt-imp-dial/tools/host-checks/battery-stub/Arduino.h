#pragma once
#include <cstddef>
#include <cstdint>
inline unsigned hostPinMv = 0;
inline uint32_t analogReadMilliVolts(uint8_t) { return hostPinMv; }
struct HostSerial { explicit operator bool() const { return false; } };
inline HostSerial Serial;
