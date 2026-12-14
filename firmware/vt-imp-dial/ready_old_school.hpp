#pragma once

#include <NimBLEDevice.h>
#include <array>
#include <cstdint>
#include <cstring>
#include <limits>
#include "ready_workout.hpp"

// Trainer+ fixed-target programs with unlimited reps. Wire fields follow Project Phoenix
// BlePacketFactory, BleConstants, and WorkoutCommandValidator at 86dff642.
// https://github.com/9thLevelSoftware/Project-Phoenix-MP/tree/86dff642
// Phoenix's ActiveSessionEngine sends one activation frame and begins polling.
// https://github.com/9thLevelSoftware/Project-Phoenix-MP/pull/474/files
namespace ready_old_school {

using Program = std::array<uint8_t, 96>;

struct VelocityRamp {
    int16_t minMmPerSecond;
    int16_t maxMmPerSecond;
    float ramp;
};

struct Profile {
    int mode;
    // Concentric down/up, then eccentric down/up, in packet order.
    VelocityRamp phases[4];
};

constexpr Profile profiles[] = {
    {ready_modes::kOldSchool, {{0, 20, 3}, {75, 600, 50}, {-1300, -1200, 100}, {-260, -110, 0}}},
    {ready_modes::kTut, {{250, 350, 7}, {450, 600, 50}, {-900, -700, 70}, {-100, -50, 14}}},
    {ready_modes::kTutBeast, {{150, 250, 7}, {350, 450, 50}, {-900, -700, 70}, {-100, -50, 28}}},
    {ready_modes::kPump, {{50, 450, 10}, {500, 600, 50}, {-700, -550, 1}, {-100, -50, 1}}},
    {ready_modes::kEccentricOnly, {{50, 550, 50}, {650, 750, 10}, {-900, -700, 70}, {-100, -50, 20}}},
};

inline const Profile* profileFor(int mode) {
    for (const auto& profile : profiles)
        if (profile.mode == mode) return &profile;
    return nullptr;
}

template <size_t N>
inline void putShort(std::array<uint8_t, N>& frame, size_t offset, int16_t value) {
    const uint16_t bits = static_cast<uint16_t>(value);
    frame[offset] = static_cast<uint8_t>(bits);
    frame[offset + 1] = static_cast<uint8_t>(bits >> 8);
}

template <size_t N>
inline void putFloat(std::array<uint8_t, N>& frame, size_t offset, float value) {
    static_assert(sizeof(float) == 4 && std::numeric_limits<float>::is_iec559,
                  "Trainer+ requires IEEE 754 binary32");
    uint32_t bits;
    std::memcpy(&bits, &value, sizeof(bits));
    for (unsigned i = 0; i < 4; ++i)
        frame[offset + i] = static_cast<uint8_t>(bits >> (8 * i));
}

inline bool makeProgram(int mode, double targetLb, int progressionKg, Program& frame) {
    frame.fill(0);
    const Profile* profile = profileFor(mode);
    if (!profile ||
        ready_modes::checkLoadSetup(mode, targetLb, progressionKg, 0, 100, false) != ready_modes::LoadSetup::Ready)
        return false;
    frame[0] = 0x04;
    frame[4] = 0xff;  // Unlimited working reps.
    // Baseline and adaptive range-of-motion rep counts.
    frame[5] = frame[6] = ready_workout::calibrationReps;
    putFloat(frame, 0x08, 5.0f);
    putFloat(frame, 0x0c, 5.0f);
    putFloat(frame, 0x1c, 5.0f);
    for (size_t offset : {0x14, 0x24}) {
        putShort(frame, offset, 250);
        putShort(frame, offset + 2, 250);
        putShort(frame, offset + 4, 200);
        putShort(frame, offset + 6, 30);
    }
    // Eccentric Only has a smaller bottom-of-rep detection window.
    if (mode == ready_modes::kEccentricOnly) putShort(frame, 0x24, 50);
    putShort(frame, 0x2c, 250);
    putShort(frame, 0x2e, 80);

    size_t offset = 0x30;
    for (const auto& phase : profile->phases) {
        putShort(frame, offset, phase.minMmPerSecond);
        putShort(frame, offset + 2, phase.maxMmPerSecond);
        putFloat(frame, offset + 4, phase.ramp);
        offset += 8;
    }
    const float targetKg = static_cast<float>(targetLb * ready_weight::kgPerLb);
    putFloat(frame, 0x54, targetKg + 10.0f);  // Firmware force limit headroom.
    putFloat(frame, 0x58, targetKg);          // Commanded force per cable.
    // The trainer applies the signed increment; the selected target and profile stay anchored.
    putFloat(frame, 0x5c, static_cast<float>(progressionKg));
    return true;
}

inline bool makeProgram(double targetLb, int progressionKg, Program& frame) {
    return makeProgram(ready_modes::kOldSchool, targetLb, progressionKg, frame);
}

using CommandObserver = void (*)(const uint8_t* bytes, size_t size);

template <size_t N>
inline bool writeCommand(NimBLEClient& client, const std::array<uint8_t, N>& frame, CommandObserver observe = nullptr) {
    static_assert(N == 96 || N == 32 || N == 4, "Unexpected trainer command size");
    if (!client.isConnected() || client.getMTU() < static_cast<uint16_t>(N + 3)) return false;
    static const NimBLEUUID serviceId("6e400001-b5a3-f393-e0a9-e50e24dcca9e");
    static const NimBLEUUID writeId("6e400002-b5a3-f393-e0a9-e50e24dcca9e");
    auto* service = client.getService(serviceId);
    auto* rx = service ? service->getCharacteristic(writeId) : nullptr;
    if (!rx || !rx->canWrite()) return false;
    if (observe) observe(frame.data(), N);
    return rx->writeValue(frame.data(), N, true);
}

inline bool start(NimBLEClient& client, int mode, double targetLb, int progressionKg,
                  CommandObserver observe = nullptr) {
    Program frame;
    return makeProgram(mode, targetLb, progressionKg, frame) && writeCommand(client, frame, observe);
}

inline bool start(NimBLEClient& client, double targetLb, int progressionKg) {
    return start(client, ready_modes::kOldSchool, targetLb, progressionKg);
}

inline bool stop(NimBLEClient& client) {
    constexpr std::array<uint8_t, 4> reset = {0x0a, 0, 0, 0};
    // A successful ATT response confirms the write, not physical unloading.
    return writeCommand(client, reset);
}

} // namespace ready_old_school
