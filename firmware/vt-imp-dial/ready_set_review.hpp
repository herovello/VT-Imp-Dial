#pragma once

#include "ready_load.hpp"
#include "ready_modes.hpp"
#include <cstdint>

namespace ready_review {

// Updated alongside the trainer counter under its lock. Reading the display
// less often than the BLE callbacks must not lose a completed rep or a peak.
struct Stats {
    int mode = ready_modes::kOldSchool;
    double targetLb = 0;
    uint32_t working = 0;
    uint32_t reached = 0;
    uint32_t below = 0;
    int peakTenthsLb = -1;
    int peakTenthsKg = -1;
    uint32_t targetCueSerial = 0;

    bool hasTarget() const { return mode == ready_modes::kTut || mode == ready_modes::kTutBeast; }
    uint32_t unknown() const { return hasTarget() ? working - reached - below : 0; }

    void sample(const ready_load::View& load) {
        if (load.peakTenthsKg > peakTenthsKg) peakTenthsKg = load.peakTenthsKg;
        if (load.peakTenthsLb > peakTenthsLb) peakTenthsLb = load.peakTenthsLb;
        if (hasTarget() && load.currentTenthsLb >= 0 && load.targetReached && !cuedThisRep_) {
            cuedThisRep_ = true;
            ++targetCueSerial;
        }
    }

    void complete(uint32_t total, ready_load::Result result) {
        if (total <= working) return;
        // Batched notifications cannot identify which individual rep reached
        // target. Keep every credited rep, with its load result unclassified.
        if (hasTarget() && total - working == 1) {
            if (result == ready_load::Result::Reached) ++reached;
            if (result == ready_load::Result::Below) ++below;
        }
        working = total;
        cuedThisRep_ = false;
    }

private:
    bool cuedThisRep_ = false;
};

struct CueEvents {
    bool rep;
    bool target;
    bool workingAdvance;
};

class Cues {
public:
    CueEvents update(uint32_t working, uint32_t targetCueSerial, int repReminder, bool targetEnabled) {
        const bool remind = !reminded_ && repReminder > 0 && working >= static_cast<uint32_t>(repReminder);
        if (remind) reminded_ = true;
        const bool target = targetEnabled && targetCueSerial != seenTargetSerial_;
        seenTargetSerial_ = targetCueSerial;
        // A delayed notification can contain multiple credited reps. Cue the
        // newest update once, without playing a backlog of late motor taps.
        const bool advance = working > lastWorking_;
        if (advance) lastWorking_ = working;
        return {remind, target, advance};
    }

private:
    uint32_t lastWorking_ = 0;
    bool reminded_ = false;
    uint32_t seenTargetSerial_ = 0;
};

// RC37: which working rep to announce now, or 0. A rep is announced at its top,
// when the grey number appears, instead of when the trainer confirms it near the
// bottom. A confirmed rep that never showed as pending is still announced then.
// If a pending rep is dropped (not counted), the next top announces that number
// again, the same way the screen shows it.
class RepCalls {
public:
    uint32_t update(uint32_t working, bool pending, bool workingAdvance) {
        if (!working && !pending) announced_ = 0;
        if (!pending && working < announced_) announced_ = working;
        const uint32_t rep = pending ? working + 1 : working;
        if (rep <= announced_ || !(pending || workingAdvance)) return 0;
        return announced_ = rep;
    }

private:
    uint32_t announced_ = 0;
};

class Overlay {
public:
    void begin(uint32_t endedMs, int summarySeconds, int restSeconds) {
        startedMs_ = endedMs;
        summaryMs_ = durationMs(summarySeconds);
        restEndMs_ = durationMs(restSeconds);
        restEnabled_ = restEndMs_ > 0;
        restTotalMs_ = restEndMs_;
    }

    void dismiss() { *this = Overlay{}; }
    bool hasSummary() const { return summaryMs_ > 0; }
    bool hasRest() const { return restEnabled_; }
    // RC33: the page stays 2 s past the end of rest so it can pulse.
    static constexpr uint32_t restPulseMs = 2000;
    bool visible(uint32_t now) const {
        const uint32_t elapsed = now - startedMs_;
        return elapsed < summaryMs_ || (restEnabled_ && elapsed < restEndMs_ + restPulseMs);
    }
    bool restPulse(uint32_t now) const {
        const uint32_t elapsed = now - startedMs_;
        return restEnabled_ && elapsed >= restEndMs_ && elapsed < restEndMs_ + restPulseMs &&
               (elapsed - restEndMs_) / 250 % 2 == 0;
    }
    uint32_t restRemainingMs(uint32_t now) const {
        const uint32_t elapsed = now - startedMs_;
        return restEnabled_ && elapsed < restEndMs_ ? restEndMs_ - elapsed : 0;
    }
    uint32_t restTotalMs() const { return restEnabled_ ? restTotalMs_ : 0; }


    unsigned restRemaining(uint32_t now) const {
        const uint32_t elapsed = now - startedMs_;
        return restEnabled_ && elapsed < restEndMs_ ? (restEndMs_ - elapsed + 999) / 1000 : 0;
    }

    // A shorter rest can be extended from zero while the summary keeps both
    // pages available. The saved durations never change during a rest.
    void adjustRest(uint32_t now, int detents) {
        if (!detents || !restEnabled_ || !visible(now)) return;
        const uint32_t elapsed = now - startedMs_;
        const uint32_t remaining = elapsed < restEndMs_ ? restEndMs_ - elapsed : 0;
        const int64_t adjusted = int64_t(remaining) + int64_t(detents) * 15000;
        const uint32_t next = adjusted <= 0 ? 0 : adjusted > maxDurationMs ? maxDurationMs : uint32_t(adjusted);
        // Keep time differences in the unsigned half-range for one set.
        restEndMs_ = elapsed > 0x7fffffffu - next ? 0x7fffffffu : elapsed + next;
        if (next > 0 && restEndMs_ - elapsed > 0 && restEndMs_ > restTotalMs_) restTotalMs_ = restEndMs_;
    }

private:
    static constexpr uint32_t maxDurationMs = 3600000;
    static uint32_t durationMs(int seconds) {
        if (seconds <= 0) return 0;
        if (seconds > int(maxDurationMs / 1000)) return maxDurationMs;
        return static_cast<uint32_t>(seconds) * 1000;
    }

    uint32_t startedMs_ = 0;
    uint32_t summaryMs_ = 0;
    uint32_t restEndMs_ = 0;
    uint32_t restTotalMs_ = 0;
    bool restEnabled_ = false;
};

} // namespace ready_review
