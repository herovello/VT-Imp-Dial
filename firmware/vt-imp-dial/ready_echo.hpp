#pragma once

#include "ready_old_school.hpp"

namespace ready_echo {

using Program = std::array<uint8_t, 32>;

constexpr bool valid(int level, int eccentricPercent) {
    return ready_modes::validEchoOptions(level, eccentricPercent);
}

// Phoenix BlePacketFactory.getEchoParams at 86dff642, in persisted Echo level order.
constexpr float kVelocity[] = {50.0f, 40.0f, 30.0f, 15.0f};
static_assert(sizeof(kVelocity) / sizeof(kVelocity[0]) == ready_modes::kLevelCount, "Missing Echo velocity");

inline bool makeProgram(int level, int eccentricPercent, Program& frame) {
    frame.fill(0);
    if (!valid(level, eccentricPercent)) return false;
    frame[0] = 0x4e;
    frame[4] = ready_workout::calibrationReps;
    frame[5] = 0xff;  // Unlimited working reps.
    const float velocity = kVelocity[level];
    ready_old_school::putShort(frame, 0x08, eccentricPercent);
    ready_old_school::putShort(frame, 0x0a, 50);  // Reference map blend.
    ready_old_school::putFloat(frame, 0x0c, 0.1f); // Concentric delay.
    ready_old_school::putFloat(frame, 0x10, 50.0f / velocity);
    ready_old_school::putFloat(frame, 0x14, velocity);
    // Eccentric duration (0x18) is zero.
    ready_old_school::putFloat(frame, 0x1c, -200.0f); // Eccentric velocity.
    return true;
}

inline bool start(NimBLEClient& client, int level, int eccentricPercent,
                  ready_old_school::CommandObserver observe = nullptr) {
    Program frame;
    return makeProgram(level, eccentricPercent, frame) && ready_old_school::writeCommand(client, frame, observe);
}

}  // namespace ready_echo
