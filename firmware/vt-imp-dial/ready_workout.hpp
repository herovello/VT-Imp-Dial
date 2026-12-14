#pragma once

#include "cable_position.hpp"
#include "ready_modes.hpp"
#include <cstdint>
#include <cstdlib>

namespace ready_workout {
constexpr int minCountdownSeconds = 1;
constexpr int maxCountdownSeconds = 10;
constexpr int defaultCountdownSeconds = 5;
constexpr int calibrationReps = 3;
constexpr int maxStallSeconds = 10;
constexpr int phoenixStallSeconds = 5;

constexpr bool validCountdown(unsigned seconds) {
    return seconds >= minCountdownSeconds && seconds <= maxCountdownSeconds;
}

// The original NVS format stores the duration alone. Save the switch and the
// remembered duration in one write, preserving every previously valid value.
constexpr int countdownOffBase = 100;
constexpr int storedCountdown(int seconds, bool enabled) {
    return enabled ? seconds : countdownOffBase + seconds;
}

inline void restoreCountdown(int stored, int& seconds, bool& enabled) {
    const bool off = stored >= countdownOffBase + minCountdownSeconds &&
                     stored <= countdownOffBase + maxCountdownSeconds;
    const bool on = validCountdown(stored);
    enabled = on; // RC32: anything unrecognised falls back to Off.
    seconds = off ? stored - countdownOffBase : validCountdown(stored) ? stored : defaultCountdownSeconds;
}

struct Selection {
    bool eligible = false;
    double targetLb = 0;
    int progressionKg = 0;
    unsigned seconds = defaultCountdownSeconds;
    int mode = ready_modes::kOldSchool;
    int echoLevel = 0;
    int eccentricPercent = 100;
    int stallSeconds = 0; // Zero leaves the trainer in charge of stalls.
    bool countdownEnabled = false;

    bool valid() const {
        return eligible && validCountdown(seconds) &&
               stallSeconds >= 0 && stallSeconds <= maxStallSeconds &&
               ready_modes::checkLoadSetup(mode, targetLb, progressionKg, echoLevel, eccentricPercent, false)
                   == ready_modes::LoadSetup::Ready;
    }
};

constexpr uint32_t motionSettleMs = 500;

// Track a bounded range so a slow but continuous pull cannot look like a hold.
class StartingPose {
public:
    bool observe(vitruvian::CablePositions p, uint32_t now, uint32_t durationMs = 1000) {
        if (!tracking_ || p.leftMm < high_.leftMm - 24 || p.leftMm > low_.leftMm + 24 ||
            p.rightMm < high_.rightMm - 24 || p.rightMm > low_.rightMm + 24) {
            tracking_ = true;
            since_ = now;
            low_ = high_ = p;
            return false;
        }
        if (p.leftMm < low_.leftMm) low_.leftMm = p.leftMm;
        if (p.rightMm < low_.rightMm) low_.rightMm = p.rightMm;
        if (p.leftMm > high_.leftMm) high_.leftMm = p.leftMm;
        if (p.rightMm > high_.rightMm) high_.rightMm = p.rightMm;
        return now - since_ >= durationMs;
    }
private:
    bool tracking_ = false;
    uint32_t since_ = 0;
    vitruvian::CablePositions low_{}, high_{};
};
inline bool samePose(vitruvian::CablePositions a, vitruvian::CablePositions b) {
    return std::abs(a.leftMm - b.leftMm) <= 24 && std::abs(a.rightMm - b.rightMm) <= 24;
}

inline bool slowCables(const uint8_t* frame) {
    const auto speed = [](const uint8_t* p) {
        const int raw = int(p[0]) + 256 * int(p[1]);
        return std::abs(raw >= 32768 ? raw - 65536 : raw);
    };
    return speed(frame + 6) <= 50 && speed(frame + 12) <= 50;
}

}  // namespace ready_workout
