#pragma once

#include "ready_modes.hpp"
#include "ready_reps.hpp"
#include "ready_set_report.hpp"
#include "ready_set_trace.hpp"
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <type_traits>

// RC32 report history. The last 10 sets and the last 6 times a waiting message
// stayed on screen for 10 seconds or more. Everything is filled in memory by the
// Bluetooth worker and written to flash only between sets (Idle or after the
// stop), so it can never slow a set down.
namespace ready_set_history {

constexpr uint32_t none = UINT32_MAX;
constexpr int kSets = 10;
constexpr int kStuck = 6;
constexpr uint32_t stuckAfterMs = 10000;
constexpr char storageName[] = "imp-history";
constexpr char storageKey[] = "history-v3";  // RC33 added the set insight fields; RC34 speed and top-ready.

enum class Settled : uint8_t { No, BelowLimit, SteadyForce, Deck };
inline const char* settledName(uint8_t v) {
    switch (static_cast<Settled>(v)) {
    case Settled::No: return "not cleared";
    case Settled::BelowLimit: return "cable force back under the resting limit";
    case Settled::SteadyForce: return "cable force held steady for 3 s";
    case Settled::Deck: return "handles back on the deck";
    }
    return "unknown";
}

struct Entry {
    uint32_t number = 0;              // Same number as the set report.
    char firmware[8]{};
    uint8_t mode = 0, spoken = 0, countdownOn = 0, countdownSeconds = 0;
    uint8_t cause = 0, startAck = 0, stopAck = 0, stopAttempts = 0;
    uint8_t flags = 0, settledBy = 0, pendingShown = 0, gapsRiddenOut = 0;
    uint16_t targetTenthLb = 0;
    uint16_t warmup = 0, warmupGoal = 0, working = 0, pendingMaxMs = 0;
    // Cable positions in mm, forces in hundredths of a kg. -1 = not seen.
    int16_t parkL = -1, parkR = -1, startL = -1, startR = -1;
    int16_t restRefL = -1, restRefR = -1, startForceL = -1, startForceR = -1;
    int16_t stopForceL = -1, stopForceR = -1, stopLimitL = -1, stopLimitR = -1;
    // Timeline in ms after the pickup was detected.
    uint32_t startRequestMs = none, startAckMs = none, firstWarmupMs = none, firstWorkingMs = none;
    uint32_t lastRepMs = none, endMs = none, stopAckMs = none, clearedMs = none;
    // Speed during the set (from the RC31 speed log).
    uint16_t setSeconds10 = 0, reads = 0, fresh = 0, failedReads = 0, longestGapMs = 0;
    uint16_t readAvgMs = 0, readMaxMs = 0, repScreenAvgMs = 0, repScreenMaxMs = 0;
    uint16_t frameAvgTenthMs = 0, frameMaxTenthMs = 0, uiStallMs = 0, connInterval = 0;
    int16_t rssi = 0;
    // RC33: set insight and signal strength across the set.
    uint16_t shortReps = 0;
    int16_t avgRangePercent = -1, speedDropPercent = -1, fullWeightRep = -1;
    int8_t leftPercent = -1, rssiWorst = 0;
    int16_t rangeBottomMm = -1, rangeTopMm = -1, countTickMm = -1, trainerTop10 = -1, trainerBottom10 = -1;
    // RC34: velocity loss (Phoenix method) and the trainer's top-ready height.
    int16_t baselineMcv = -1, lastMcv = -1, baselineRep = -1, maxLossPercent = -1;
    int16_t topReadyMm = -1;
    uint16_t topReadySeen = 0;
    uint8_t slowStreakAtEnd = 0;
};

struct Stuck {
    uint32_t number = 0, setNumber = 0, uptimeS = 0, shownMs = 0;
    char message[40]{};
    uint8_t phase = 0, deckStatus = 0, slow = 0, parkKnown = 0;
    int16_t forceL = -1, forceR = -1, limitL = -1, limitR = -1;
    int16_t restRefL = -1, restRefR = -1, deckL = -1, deckR = -1;
    int16_t posL = -1, posR = -1, parkL = -1, parkR = -1;
};

struct Saved {
    uint32_t version = 3;
    uint32_t head = 0, stuckHead = 0, stuckCount = 0;
    Entry sets[kSets];
    Stuck stuck[kStuck];
    bool valid() const { return version == 3 && head < kSets && stuckHead < kStuck; }
};
static_assert(std::is_trivially_copyable<Saved>::value && sizeof(Saved) <= 2400,
              "Report history must stay one small NVS blob");

inline int16_t clamp16(long v) {
    return static_cast<int16_t>(v < -32768 ? -32768 : v > 32767 ? 32767 : v);
}
inline uint16_t clampU16(uint32_t v) { return static_cast<uint16_t>(v > 65535 ? 65535 : v); }

template <class Output>
inline void printMs(Output& out, const char* label, uint32_t ms) {
    if (ms == none) return;
    out.printf("    %-24s %lu.%02lu s\r\n", label, (unsigned long)(ms / 1000), (unsigned long)(ms / 10 % 100));
}

template <class Output>
inline void printForcePair(Output& out, const char* label, int16_t l, int16_t r) {
    if (l < 0 && r < 0) return;
    out.printf("    %-24s L %d.%02d kg  R %d.%02d kg\r\n", label, l / 100, (l < 0 ? -l : l) % 100,
               r / 100, (r < 0 ? -r : r) % 100);
}

template <class Output>
inline void printEntry(Output& out, const Entry& e) {
    out.printf("  Set %lu (%s): %s, %u.%u lb, %s start, countdown %s",
               (unsigned long)e.number, e.firmware,
               ready_modes::name(e.mode),
               unsigned(e.targetTenthLb / 10), unsigned(e.targetTenthLb % 10),
               e.spoken ? "voice" : "motion", e.countdownOn ? "on" : "off");
    if (e.countdownOn) out.printf(" (%u s)", unsigned(e.countdownSeconds));
    out.print("\r\n");
    out.printf("    Reps: warmup %u/%u, working %u | pending rep shown %u times, longest %u ms\r\n",
               unsigned(e.warmup), unsigned(e.warmupGoal), unsigned(e.working),
               unsigned(e.pendingShown), unsigned(e.pendingMaxMs));
    out.printf("    Ended by: %s | start %s | stop %s after %u attempt(s)\r\n",
               ready_set_report::causeName(static_cast<ready_set_report::Cause>(e.cause)),
               ready_set_report::writeName(static_cast<ready_set_report::Write>(e.startAck)),
               ready_set_report::writeName(static_cast<ready_set_report::Write>(e.stopAck)),
               unsigned(e.stopAttempts));
    out.printf("    Cleared by: %s\r\n", settledName(e.settledBy));
    out.println("    Timeline after pickup:");
    printMs(out, "start sent", e.startRequestMs);
    printMs(out, "trainer accepted start", e.startAckMs);
    printMs(out, "first warmup rep", e.firstWarmupMs);
    printMs(out, "first working rep", e.firstWorkingMs);
    printMs(out, "last rep", e.lastRepMs);
    printMs(out, "set ended", e.endMs);
    printMs(out, "trainer accepted stop", e.stopAckMs);
    printMs(out, "ready for next set", e.clearedMs);
    if (e.parkL >= 0) out.printf("    Learned start height:    L %d mm  R %d mm\r\n", e.parkL, e.parkR);
    if (e.startL >= 0) out.printf("    Position at start:       L %d mm  R %d mm\r\n", e.startL, e.startR);
    printForcePair(out, "Resting force before set", e.restRefL, e.restRefR);
    printForcePair(out, "Force at start", e.startForceL, e.startForceR);
    printForcePair(out, "Force after stop", e.stopForceL, e.stopForceR);
    printForcePair(out, "Limit after stop", e.stopLimitL, e.stopLimitR);
    if (e.setSeconds10) {
        const uint32_t s10 = e.setSeconds10 ? e.setSeconds10 : 1;
        out.printf("    Speed: %u reads (%lu.%lu/s), fresh %u, failed %u, longest gap %u ms, read avg/max %u/%u ms\r\n",
                   unsigned(e.reads), (unsigned long)(e.reads * 10UL / s10), (unsigned long)(e.reads * 100UL / s10 % 10),
                   unsigned(e.fresh), unsigned(e.failedReads), unsigned(e.longestGapMs),
                   unsigned(e.readAvgMs), unsigned(e.readMaxMs));
        out.printf("    Screen: rep to screen avg/max %u/%u ms, frame avg/max %u.%u/%u.%u ms, longest UI stall %u ms\r\n",
                   unsigned(e.repScreenAvgMs), unsigned(e.repScreenMaxMs),
                   unsigned(e.frameAvgTenthMs / 10), unsigned(e.frameAvgTenthMs % 10),
                   unsigned(e.frameMaxTenthMs / 10), unsigned(e.frameMaxTenthMs % 10), unsigned(e.uiStallMs));
        if (e.connInterval)
            out.printf("    Link: interval %u.%02u ms, signal avg %d dBm, worst %d dBm, gaps ridden out %u\r\n",
                       unsigned(e.connInterval * 125 / 100), unsigned(e.connInterval * 125 % 100),
                       int(e.rssi), int(e.rssiWorst), unsigned(e.gapsRiddenOut));
    }
    if (e.avgRangePercent >= 0 || e.shortReps)
        out.printf("    Insight: range avg %d%%, short reps %u, left share %d%%, speed drop %d%%, full weight %s%d\r\n",
                   int(e.avgRangePercent), unsigned(e.shortReps), int(e.leftPercent), int(e.speedDropPercent),
                   e.fullWeightRep == 0 ? "never " : "by rep ", int(e.fullWeightRep));
    if (e.rangeTopMm >= 0)
        out.printf("    Learned rep range: %d to %d mm, counts from %d mm | trainer range values x10: top %d, bottom %d\r\n",
                   int(e.rangeBottomMm), int(e.rangeTopMm), int(e.countTickMm), int(e.trainerTop10), int(e.trainerBottom10));
    if (e.topReadySeen)
        out.printf("    Trainer top-ready: seen on %u reps, median height %d mm (locks the counts-here tick)\r\n",
                   unsigned(e.topReadySeen), int(e.topReadyMm));
    else if (e.rangeTopMm >= 0)
        out.printf("    Trainer top-ready: not seen; tick estimated from reps\r\n");
    if (e.baselineMcv > 0)
        out.printf("    Velocity: first full-weight rep %d (%d mm/s), last %d mm/s, loss now %d%%, worst %d%%%s\r\n",
                   int(e.baselineRep), int(e.baselineMcv), int(e.lastMcv), int(e.speedDropPercent), int(e.maxLossPercent),
                   e.slowStreakAtEnd >= 2 ? " | ended on 2 slow reps in a row" : "");
}

template <class Output>
inline void printStuck(Output& out, const Stuck& s, bool live) {
    if (!live) {
        out.printf("  #%lu at %lu s after boot, set %lu: \"%s\" for %lu s\r\n",
                   (unsigned long)s.number, (unsigned long)s.uptimeS, (unsigned long)s.setNumber,
                   s.message, (unsigned long)(s.shownMs / 1000));
    } else {
        out.printf("  Showing: \"%s\"\r\n", s.message[0] ? s.message : "nothing waiting");
        if (s.message[0]) out.printf("  For: %lu s\r\n", (unsigned long)(s.shownMs / 1000));
    }
    out.printf("    Phase: %s | cables %s\r\n",
               ready_set_trace::phaseName(static_cast<ready_reps::Phase>(s.phase)), s.slow ? "still" : "moving");
    printForcePair(out, "Cable force", s.forceL, s.forceR);
    printForcePair(out, "Limit it must be under", s.limitL, s.limitR);
    printForcePair(out, "Learned resting force", s.restRefL, s.restRefR);
    printForcePair(out, "Bare deck force", s.deckL, s.deckR);
    if (s.posL >= 0 || s.posR >= 0) out.printf("    %-24s L %d mm  R %d mm\r\n", "Cable position", s.posL, s.posR);
    if (s.parkKnown) out.printf("    %-24s L %d mm  R %d mm\r\n", "Learned start height", s.parkL, s.parkR);
}

template <class Output>
inline void print(Output& out, const Saved& h) {
    out.println("Recent sets (newest first)");
    int shown = 0;
    for (int i = 0; i < kSets; ++i) {
        const auto& e = h.sets[(h.head + kSets - i) % kSets];
        if (!e.number) continue;
        printEntry(out, e);
        ++shown;
    }
    if (!shown) out.println("  No sets recorded yet.");
    out.println("Stuck screens (newest first)");
    shown = 0;
    for (int i = 0; i < kStuck && i < int(h.stuckCount); ++i) {
        const auto& s = h.stuck[(h.stuckHead + kStuck - i) % kStuck];
        if (!s.number) continue;
        printStuck(out, s, false);
        ++shown;
    }
    if (!shown) out.println("  None recorded.");
}

}  // namespace ready_set_history
