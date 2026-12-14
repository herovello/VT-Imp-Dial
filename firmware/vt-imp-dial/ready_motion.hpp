#pragma once

#include "cable_position.hpp"
#include <algorithm>
#include <cstddef>
#include <cstdint>

// An unloaded cable test. These counts describe cable trips on the knob.
namespace ready_motion {

class Counter {
public:
    void reset() { *this = Counter{}; }
    uint32_t completed() const { return completed_; }
    bool hasBaseline() const { return hasBaseline_; }
    bool readyToCount() const { return hasBaseline_ && phase_ != Phase::NeedRest; }
    uint32_t lastSampleMs() const { return lastSampleMs_; }
    static constexpr uint32_t maxGapMs = 750;
    static constexpr uint32_t holdMs = 1000;
    static bool validFrame(const uint8_t* frame, std::size_t size) {
        vitruvian::CablePositions position;
        return readPositions(frame, size, position);
    }

    bool sample(const uint8_t* frame, std::size_t size, uint32_t nowMs) {
        vitruvian::CablePositions position;
        if (!readPositions(frame, size, position)) return false;

        // On this unit the leading LE counter advanced ~8,100 per 8-second read.
        // Compare modulo 2^32 so delayed/duplicate frames cannot complete a trip.
        uint32_t stamp = 0;
        for (unsigned i = 0; i < 4; ++i) stamp |= uint32_t(frame[i]) << (8 * i);
        if (haveSample_) {
            const uint32_t deviceElapsed = stamp - lastStamp_;
            const uint32_t hostElapsed = nowMs - lastSampleMs_;
            if (!deviceElapsed || deviceElapsed >= 0x80000000u || hostElapsed >= 0x80000000u)
                return false;
            if (deviceElapsed > maxGapMs || hostElapsed > maxGapMs) {
                phase_ = Phase::NeedRest;
                clearTrip();
                holding_ = false;
            }
        }
        haveSample_ = true;
        lastStamp_ = stamp;
        lastSampleMs_ = nowMs;

        if (!hasBaseline_) {
            captureStart(position, nowMs);
            return false;
        }

        const int left = position.leftMm - baseline_.leftMm;
        const int right = position.rightMm - baseline_.rightMm;
        const bool atRest = nearZero(left) && nearZero(right);

        // Going below the exercise start (e.g. putting a shoulder-press bar
        // down) cancels the pending trip. Keep the original start position.
        if (left < -restMm || right < -restMm) {
            phase_ = Phase::NeedRest;
            clearTrip();
            return false;
        }
        if (phase_ == Phase::NeedRest) {
            if (settledAtStart(position, atRest)) phase_ = Phase::Ready;
            return false;
        }
        if (phase_ == Phase::Ready && atRest) return false;
        phase_ = Phase::Moving;
        // Use the smaller of consecutive samples to reject one-frame spikes.
        // Peak tracking is independent, so the hands can reach the top at
        // different times before they return to the common starting pose.
        peak_.leftMm = std::max(peak_.leftMm, std::min(previous_.leftMm, left));
        peak_.rightMm = std::max(peak_.rightMm, std::min(previous_.rightMm, right));
        previous_ = {left, right};
        if (!settledAtStart(position, atRest)) return false;
        const bool credited = completed_ != UINT32_MAX && qualifyTrip();
        clearTrip();
        phase_ = Phase::Ready;
        if (credited) ++completed_;
        return credited;
    }

private:
    // The knob's unloaded test uses these thresholds to learn exercise range.
    static constexpr int extendMm = 150;
    static constexpr int restMm = 50;
    static constexpr int steadyMm = 24;
    static bool steady(int distance) { return distance >= -steadyMm && distance <= steadyMm; }
    static bool plausible(int p) { return p >= -10000 && p <= 10000; }
    static bool nearZero(int p) { return p >= -restMm && p <= restMm; }
    static bool readPositions(const uint8_t* frame, std::size_t size,
                              vitruvian::CablePositions& position) {
        return vitruvian::decodeCablePositions(frame, size, position) &&
               plausible(position.leftMm) && plausible(position.rightMm);
    }

    void captureStart(const vitruvian::CablePositions& pos, uint32_t nowMs) {
        // Bound the full range seen in the hold, so slow drift between adjacent
        // samples cannot lock a moving start. Each cable gets its own origin.
        if (!holding_ || pos.leftMm < holdMax_.leftMm - steadyMm || pos.leftMm > holdMin_.leftMm + steadyMm ||
            pos.rightMm < holdMax_.rightMm - steadyMm || pos.rightMm > holdMin_.rightMm + steadyMm) {
            holdMin_ = holdMax_ = pos;
            holdSince_ = nowMs;
            holding_ = true;
            return;
        }
        if (pos.leftMm < holdMin_.leftMm) holdMin_.leftMm = pos.leftMm;
        if (pos.rightMm < holdMin_.rightMm) holdMin_.rightMm = pos.rightMm;
        if (pos.leftMm > holdMax_.leftMm) holdMax_.leftMm = pos.leftMm;
        if (pos.rightMm > holdMax_.rightMm) holdMax_.rightMm = pos.rightMm;
        if (nowMs - holdSince_ < holdMs) return;
        baseline_ = {(holdMin_.leftMm + holdMax_.leftMm) / 2, (holdMin_.rightMm + holdMax_.rightMm) / 2};
        hasBaseline_ = true;
        phase_ = Phase::Ready;
    }

    bool settledAtStart(const vitruvian::CablePositions& pos, bool atRest) {
        // Require two nearby samples to avoid crediting a quick pass through
        // the exercise start on the way to the deck.
        const bool settled = atRest && haveRestSample_ &&
            steady(pos.leftMm - lastRest_.leftMm) && steady(pos.rightMm - lastRest_.rightMm);
        haveRestSample_ = atRest && !settled;
        lastRest_ = pos;
        return settled;
    }

    void clearTrip() {
        previous_ = peak_ = {};
        haveRestSample_ = false;
    }

    static int workingTop(const int (&warmupPeaks)[3]) {
        int n = 0, sum = 0, lowest = 0, highest = 0;
        for (const int peak : warmupPeaks) {
            if (peak < extendMm) continue;
            if (n == 0 || peak < lowest) lowest = peak;
            if (peak > highest) highest = peak;
            sum += peak;
            ++n;
        }
        if (!n) return 0;
        const int typical = n == 3 ? sum - lowest - highest : sum / n;
        const int tolerance = std::min(typical / 10, 50);
        return typical - tolerance < extendMm ? extendMm : typical - tolerance;
    }

    bool qualifyTrip() {
        if (completed_ < 3) {
            const int sides = (peak_.leftMm >= extendMm ? 1 : 0) | (peak_.rightMm >= extendMm ? 2 : 0);
            if (!sides) return false;
            if (sides == 3) ++bilateralWarmups_;
            else singleSides_ |= sides;
            warmupPeaks_[0][completed_] = peak_.leftMm;
            warmupPeaks_[1][completed_] = peak_.rightMm;
            if (completed_ == 2)
                top_ = {workingTop(warmupPeaks_[0]), workingTop(warmupPeaks_[1])};
            return true;
        }
        const bool left = top_.leftMm && peak_.leftMm >= top_.leftMm;
        const bool right = top_.rightMm && peak_.rightMm >= top_.rightMm;
        if (bilateralWarmups_ >= 2) return left && right;
        return ((singleSides_ & 1) && left) || ((singleSides_ & 2) && right);
    }

    enum class Phase { NeedRest, Ready, Moving };
    Phase phase_ = Phase::NeedRest;
    bool haveSample_ = false;
    bool hasBaseline_ = false;
    bool holding_ = false;
    uint32_t holdSince_ = 0;
    vitruvian::CablePositions holdMin_{}, holdMax_{};
    vitruvian::CablePositions lastRest_{};
    vitruvian::CablePositions baseline_{};
    uint32_t lastStamp_ = 0;
    uint32_t lastSampleMs_ = 0;
    uint32_t completed_ = 0;
    bool haveRestSample_ = false;
    vitruvian::CablePositions previous_{}, peak_{}, top_{};
    int warmupPeaks_[2][3]{};
    int bilateralWarmups_ = 0, singleSides_ = 0;
};
} // namespace ready_motion
