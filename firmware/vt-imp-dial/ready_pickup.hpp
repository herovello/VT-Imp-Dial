#pragma once

#include "cable_position.hpp"
#include <cstddef>
#include <cstdint>

namespace ready_pickup {

// Monitor timestamps and the independently observed physical deck. Relative
// pickup intent is evaluated separately using the current set's resting pose.
class Detector {
public:
    void reset() { *this = Detector{}; }
    uint32_t timestamp() const { return lastStamp_; }
    bool fresh() const { return fresh_; }
    bool continuous() const { return continuous_; }
    bool docked() const { return atRest(last_.leftMm, dock_.leftMm) && atRest(last_.rightMm, dock_.rightMm); }
    bool nearDockOrigin() const { return nearDock(last_.leftMm) && nearDock(last_.rightMm); }
    vitruvian::CablePositions position() const { return last_; }

    void sample(const uint8_t* frame, std::size_t size, uint32_t nowMs) {
        fresh_ = false;
        continuous_ = false;
        vitruvian::CablePositions pos;
        if (!vitruvian::decodeCablePositions(frame, size, pos) ||
            !plausible(pos.leftMm) || !plausible(pos.rightMm)) {
            learningDock_ = false;
            return;
        }
        const uint32_t stamp = uint32_t(frame[0]) | (uint32_t(frame[1]) << 8) |
            (uint32_t(frame[2]) << 16) | (uint32_t(frame[3]) << 24);
        const uint32_t elapsed = stamp - lastStamp_;
        const uint32_t hostElapsed = nowMs - lastSampleMs_;
        if (haveSample_ && (!elapsed || elapsed >= 0x80000000u || hostElapsed >= 0x80000000u))
            return;

        fresh_ = true;
        continuous_ = haveSample_ && elapsed <= maxGapMs && hostElapsed <= maxGapMs;
        if (!continuous_) {
            learningDock_ = false;
            haveDock_ = false;
        }
        last_ = pos;
        lastStamp_ = stamp;
        lastSampleMs_ = nowMs;
        haveSample_ = true;

        if (haveDock_) return;
        if (!nearDockOrigin()) learningDock_ = false;
        else if (!learningDock_) {
            learningDock_ = true;
            dockSince_ = nowMs;
        } else if (nowMs - dockSince_ >= 400) {
            dock_ = pos;
            haveDock_ = true;
        }
    }

private:
    static constexpr int releaseMm = 50;
    static constexpr uint32_t maxGapMs = 750;
    static bool plausible(int position) { return position >= -10000 && position <= 10000; }
    static bool nearDock(int position) { return position > -releaseMm && position < releaseMm; }
    static bool atRest(int position, int dock) {
        return position > -releaseMm && position < dock + releaseMm;
    }
    vitruvian::CablePositions dock_{}, last_{};
    bool haveSample_ = false, learningDock_ = false, haveDock_ = false;
    uint32_t lastStamp_ = 0, lastSampleMs_ = 0, dockSince_ = 0;
    bool fresh_ = false, continuous_ = false;
};

} // namespace ready_pickup
