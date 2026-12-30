#pragma once

namespace ready_battery {

// V1.1: what the face shows is a stage, 0 (empty) to 4 (full), not a
// percentage. The rail reads USB while plugged in, so charging cannot be told
// apart from full, and the face shows USB with a bolt the whole time.
constexpr int unknown = -1;
constexpr int external = -2;
constexpr int fullLevel = 4;

inline bool isLevel(int shown) { return shown >= 0 && shown <= fullLevel; }

}  // namespace ready_battery
