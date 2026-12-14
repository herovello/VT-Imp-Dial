#pragma once

#include "cable_position.hpp"
#include "phoenix_stall.hpp"
#include "ready_reps.hpp"

namespace ready_stall {

enum class End { None, TimedStall, NativeDeload, ReturnedToRest };

// Samples must show a real change from working resistance back to the
// independent, pre-pickup force reference on both cables. This distinguishes
// a held weight or naturally light phase from sustained evidence of release.
class ReturnDetector {
public:
    void interrupt() { *this = {}; }

    void repBoundary() {
        timing_ = false;
        nativePending_ = false;
    }

    // A selected target can be lighter than the released sensor reading.
    // Only count that direction with credited work, a known fixed target,
    // and a nonzero measurement close to that target on the moving cable.
    static bool loadedChannel(int force, int baseline, double targetCentiKg, bool credited) {
        if (baseline < 0 || force <= 0) return false;
        if (force >= baseline + loadRise) return true;
        return credited && targetCentiKg >= 90.0 && targetCentiKg <= baseline - loadRise &&
               force <= baseline - loadRise && force >= 50 &&
               std::abs(force - targetCentiKg) <= std::max(10.0, targetCentiKg * 0.20);
    }

    End sample(uint32_t now, vitruvian::CablePositions p, unsigned loadedSides, unsigned awaySides,
               bool atRest, bool low, bool slow, bool echo, bool deloadEdge, bool credited,
               int forceL, int forceR, int baselineL, int baselineR) {
        if (baselineL < 0 || baselineR < 0) {
            interrupt();
            return End::None;
        }
        const unsigned loadedAway = loadedSides & awaySides;
        if (loadedAway) {
            if (!(loadingSides_ & loadedAway)) loadSince_ = now;
            else if (now - loadSince_ >= 80) hadWorkingLoad_ = true;
            loadingSides_ = loadedAway;
            lastLoaded_ = now;
        } else loadingSides_ = 0;

        if (deloadEdge && !echo && hadWorkingLoad_ && now - lastLoaded_ <= 2000) {
            nativePending_ = true;
            nativeLowSeen_ = false;
            nativeAt_ = now;
        }
        if (nativePending_ && now - nativeAt_ > 6000) nativePending_ = false;
        const bool matched = low && std::abs(forceL - baselineL) <= forceBand &&
                                    std::abs(forceR - baselineR) <= forceBand;
        // A deload edge may precede the actual drop. If force never drops or
        // rises again after reaching the idle band, this edge is spent.
        if (nativePending_) {
            if (matched) nativeLowSeen_ = true;
            if (loadedSides && (nativeLowSeen_ || now - nativeAt_ > 1500))
                nativePending_ = false;
        }
        if (!hadWorkingLoad_ || !(nativePending_ || (atRest && credited)) || !matched || !slow) {
            timing_ = false;
            return End::None;
        }
        if (!timing_ || !ready_workout::samePose(p, quietPosition_)) {
            timing_ = true;
            quietAt_ = now;
            quietPosition_ = p;
            return End::None;
        }
        if (now - quietAt_ < quietDurationMs) return End::None;
        const End reason = nativePending_ ? End::NativeDeload : End::ReturnedToRest;
        interrupt();
        return reason;
    }

private:
    static constexpr int loadRise = 50;    // 0.50 kg above this set's resting reference
    static constexpr int forceBand = 25;   // within 0.25 kg on each cable
    static constexpr uint32_t quietDurationMs = 2500;
    unsigned loadingSides_ = 0;
    bool hadWorkingLoad_ = false, nativePending_ = false, nativeLowSeen_ = false, timing_ = false;
    uint32_t loadSince_ = 0, lastLoaded_ = 0, nativeAt_ = 0, quietAt_ = 0;
    vitruvian::CablePositions quietPosition_{};
};

// One adapter per active set. Only the BLE worker calls it, with fresh,
// validated 26-byte monitor frames and counters from this trainer session.
class WorkingSet {
public:
    // Observe status even between sets. A sticky release bit from a prior set
    // or first frame on reconnect is not a new release in this working set.
    bool observeDeload(uint32_t now, const uint8_t* frame, bool continuous) {
        const bool high = (ready_reps::u16le(frame + 16) & 0x8000u) != 0;
        const bool rising = continuous && sawStatus_ && !statusHigh_ && high;
        sawStatus_ = true;
        statusHigh_ = high;
        if (!rising || (emittedDeload_ && now - lastDeloadMs_ <= 2000)) return false;
        lastDeloadMs_ = now;
        emittedDeload_ = true;
        return true;
    }

    void begin(uint32_t now, vitruvian::CablePositions position) {
        detector_.reset();
        release_.interrupt();
        startedMs_ = now;
        low_ = high_ = position;
        sawFrame_ = false;
        filtered_ = false;
        workingCount_ = 0;
    }

    End observeEnd(uint32_t now, const uint8_t* frame, vitruvian::CablePositions p,
                   bool docked, const ready_reps::View& reps, bool repDuringRead, bool echo,
                   bool deloadOccurred, unsigned stallSeconds, const vitruvian::CablePositions* rackExtension,
                   bool atMarkedRest, bool restingTension, int restL, int restR) {
        const uint32_t stamp = ready_reps::u32le(frame);
        const bool gap = sawFrame_ && (stamp - lastStamp_ > 500 || now - lastHostMs_ > 500);
        const bool jumped = sawFrame_ && (std::abs(p.leftMm - previous_.leftMm) > 200 ||
                                           std::abs(p.rightMm - previous_.rightMm) > 200);
        const bool first = !sawFrame_;
        previous_ = p;
        lastStamp_ = stamp;
        lastHostMs_ = now;
        sawFrame_ = true;
        // Phoenix MonitorDataProcessor strict validation catches position jumps
        // and loads above 110 kg/cable. A discarded frame cannot advance this timer.
        if (jumped || ready_reps::u16le(frame + 8) > 11000 || ready_reps::u16le(frame + 14) > 11000) {
            detector_.invalidateTelemetry();
            release_.interrupt();
            filtered_ = true;
            return End::None;
        }
        low_.leftMm = std::min(low_.leftMm, p.leftMm);
        high_.leftMm = std::max(high_.leftMm, p.leftMm);
        low_.rightMm = std::min(low_.rightMm, p.rightMm);
        high_.rightMm = std::max(high_.rightMm, p.rightMm);
        // Phoenix uses the first raw velocity as the EMA seed, with alpha 0.3.
        // Reseed after interrupted telemetry before starting a fresh interval.
        const int rawA = velocity(frame + 6);
        const int rawB = velocity(frame + 12);
        if (first || gap || filtered_) {
            detector_.invalidateTelemetry();
            release_.interrupt();
            velocityA_ = rawA;
            velocityB_ = rawB;
            filtered_ = false;
        } else {
            velocityA_ += 0.3 * (rawA - velocityA_);
            velocityB_ += 0.3 * (rawB - velocityB_);
        }
        if (reps.working != workingCount_) {
            detector_.onCompletedRep();
            release_.repBoundary();
            workingCount_ = reps.working;
        }
        const bool working = reps.working || (reps.warmupTarget && reps.warmup >= reps.warmupTarget);
        // A frame straddling a rep notification cannot establish ordering.
        if (!working || repDuringRead) {
            detector_.invalidateTelemetry();
            release_.repBoundary();
            return End::None;
        }
        knob::StallSample sample;
        // Phoenix ProtocolParser.parseMonitor: signed little-endian mm/s.
        sample.velocityAmmPerSec = velocityA_;
        sample.velocityBmmPerSec = velocityB_;
        // Keep raw signed coordinates above for range and jump detection.
        // In rack setups the measured travel from park can run either way.
        const auto inUseDistance = rackExtension ? *rackExtension : p;
        sample.positionAmm = docked ? 0 : inUseDistance.leftMm;
        sample.positionBmm = docked ? 0 : inUseDistance.rightMm;
        sample.meaningfulRange = high_.leftMm - low_.leftMm >= 500 || high_.rightMm - low_.rightMm >= 500;
        sample.setElapsedMs = now - startedMs_;
        sample.echo = echo;
        sample.deloadOccurred = deloadOccurred;
        const int forceL = ready_reps::u16le(frame + 8), forceR = ready_reps::u16le(frame + 14);
        const double targetCentiKg = echo ? 0 : reps.review.targetLb * 45.359237;
        const bool credited = reps.working > 0;
        const unsigned loadedSides =
            (ReturnDetector::loadedChannel(forceL, restL, targetCentiKg, credited) ? 1u : 0u) |
            (ReturnDetector::loadedChannel(forceR, restR, targetCentiKg, credited) ? 2u : 0u);
        const unsigned awaySides = (!docked && !atMarkedRest) ?
            ((std::abs(inUseDistance.leftMm) >= 50 ? 1u : 0u) |
             (std::abs(inUseDistance.rightMm) >= 50 ? 2u : 0u)) : 0u;
        // Cable distance alone can approach zero at a loaded shoulder press
        // starting height. A force change on a side that actually traveled in
        // this set keeps the owner's selected timer available at that height.
        const int minTravel = credited ? 25 : 50;
        const unsigned traveledSides =
            (high_.leftMm - low_.leftMm >= minTravel ? 1u : 0u) |
            (high_.rightMm - low_.rightMm >= minTravel ? 2u : 0u);
        sample.measuredInUse = (loadedSides & traveledSides) != 0;
        if (credited && sample.measuredInUse) sample.meaningfulRange = true;
        const End release = release_.sample(now, p, loadedSides, awaySides, atMarkedRest || docked,
            restingTension, std::abs(rawA) <= 50 && std::abs(rawB) <= 50, echo, deloadOccurred,
            credited, forceL, forceR, restL, restR);
        if (release != End::None) return release;
        return stallSeconds && detector_.sample(now, sample, stallSeconds * 1000u) ? End::TimedStall : End::None;
    }

private:
    static int velocity(const uint8_t* bytes) {
        const int32_t raw = ready_reps::u16le(bytes);
        return raw < 32768 ? raw : raw - 65536;
    }

    knob::PhoenixStall detector_;
    ReturnDetector release_;
    vitruvian::CablePositions low_{}, high_{}, previous_{};
    uint32_t startedMs_ = 0, lastStamp_ = 0, lastHostMs_ = 0, workingCount_ = 0;
    double velocityA_ = 0, velocityB_ = 0;
    bool sawFrame_ = false, filtered_ = false;
    bool sawStatus_ = false, statusHigh_ = false, emittedDeload_ = false;
    uint32_t lastDeloadMs_ = 0;
};

} // namespace ready_stall
