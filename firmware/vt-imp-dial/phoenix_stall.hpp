#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <optional>

namespace knob {

// A fresh synchronized motion sample from the current open-ended working set.
// The adapter validates the connection, set identity, calibration and rep counts.
struct StallSample {
    double velocityAmmPerSec = 0;
    double velocityBmmPerSec = 0;
    double positionAmm = 0;
    double positionBmm = 0;
    std::uint32_t setElapsedMs = 0;
    bool meaningfulRange = false; // Phoenix's recorded range-of-motion span gate (500 mm).
    bool measuredInUse = false; // V-Dial: active force on a cable that traveled in this set.
    bool echo = false;
    bool deloadOccurred = false; // One fresh machine event, never a latched flag or warning.
};

// Phoenix's Just Lift stall detection with an adjustable expiry. Reference implementation
// and subsequent valid-rep fix: https://github.com/9thLevelSoftware/Project-Phoenix-MP/pull/654
// https://github.com/9thLevelSoftware/Project-Phoenix-MP/releases/tag/v1.0.3
// PR #1412 corrected position/velocity units and scaled the thresholds tenfold:
// https://github.com/9thLevelSoftware/Project-Phoenix-MP/pull/1412
// Phoenix's separate 2.5-second racked-handle finish, VBT coaching defer window and
// routine-specific rules are outside this monitor. No BLE or physical motor control.
class PhoenixStall {
public:
    // Start a new set only after the consumer has established its identity.
    void reset() {
        invalidateTelemetry();
        stopIssued_ = false;
    }

    void onCompletedRep() { clearCountdown(); }

    void invalidateTelemetry() {
        clearCountdown();
        previousSampleMs_.reset();
    }

    // Return true once, on the first qualifying fresh sample at/after expiry.
    // Use a monotonic millisecond clock; unsigned subtraction permits clock wrap.
    bool sample(std::uint32_t nowMs, const StallSample& s, std::uint32_t timeoutMs = 5000) {
        if (stopIssued_) return false;
        if (!std::isfinite(s.velocityAmmPerSec) || !std::isfinite(s.velocityBmmPerSec) ||
            !std::isfinite(s.positionAmm) || !std::isfinite(s.positionBmm)) {
            invalidateTelemetry();
            return false;
        }
        if (previousSampleMs_) {
            const std::uint32_t delta = nowMs - *previousSampleMs_;
            if (delta == 0 || delta >= 0x80000000u) return false; // Duplicate or older sample.
            // Local continuity policy: missing telemetry cannot contribute to the timeout.
            // Tune this gap limit after measuring actual notification cadence.
            if (delta > 500) clearCountdown();
        }
        previousSampleMs_ = nowMs;

        if (!s.meaningfulRange && s.setElapsedMs < 8000) {
            clearCountdown();
            return false;
        }

        const double speed = std::max(std::abs(s.velocityAmmPerSec), std::abs(s.velocityBmmPerSec));
        const bool inUse = s.measuredInUse || std::max(s.positionAmm, s.positionBmm) > 100.0;
        if (s.deloadOccurred && !s.echo) {
            if (!sinceMs_) sinceMs_ = nowMs;
            deloadArmed_ = true; // A released cable can retract while this timer is running.
        }
        if (speed > 100.0 || (!inUse && !deloadArmed_)) {
            clearCountdown();
            return false;
        }
        if (!sinceMs_ && speed < 25.0 && inUse) sinceMs_ = nowMs;
        if (sinceMs_ && nowMs - *sinceMs_ >= timeoutMs) {
            stopIssued_ = true;
            return true;
        }
        return false;
    }

private:
    void clearCountdown() {
        sinceMs_.reset();
        deloadArmed_ = false;
    }

    std::optional<std::uint32_t> previousSampleMs_;
    std::optional<std::uint32_t> sinceMs_;
    bool deloadArmed_ = false;
    bool stopIssued_ = false;
};

} // namespace knob
