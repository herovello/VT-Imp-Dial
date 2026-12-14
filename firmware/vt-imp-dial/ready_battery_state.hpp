#pragma once
#include <cstdint>

namespace ready_battery {

// V1: on USB power the face alternates USB with a charging bolt. The bolt
// frame is sent as charging + the last battery reading taken before USB
// (101 when none). The rail reads USB, not the cell, so that number cannot
// change while plugged in, and charging cannot be told apart from full.
constexpr int charging = 1000;
constexpr int chargingUnknown = charging + 101;
constexpr uint32_t alternateMs = 2000;

inline bool isCharging(int shown) { return shown >= charging && shown <= chargingUnknown; }
inline int chargingPercent(int shown) { return shown - charging; }  // 101 = unknown

}  // namespace ready_battery
