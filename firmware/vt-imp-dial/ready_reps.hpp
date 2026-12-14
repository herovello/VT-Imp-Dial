#pragma once

#include <cstddef>
#include <cstdint>
#include "ready_load.hpp"
#include "ready_set_insight.hpp"
#include "ready_set_review.hpp"
#include "ready_workout.hpp"

namespace ready_reps {
enum class Source { Idle, Trainer, Motion, AutoMotion };
enum class Phase { Idle, Countdown, Starting, Active, Stopping, StopUnknown, StopSent, StartFailed };
enum class Status { Waiting, Receiving, Unavailable };
enum class DeckStatus { Waiting, ReturnHandles, Tension, Telemetry, Storage, Position };
inline const char* deckHint(DeckStatus status) {
    switch (status) {
        case DeckStatus::Waiting: return "Waiting for cable readings";
        case DeckStatus::ReturnHandles: return "Return handles to deck";
        case DeckStatus::Tension: return "Waiting for tension to settle";
        case DeckStatus::Telemetry: return "Waiting for cable readings";
        case DeckStatus::Storage: return "Saving set completion";
        case DeckStatus::Position: return "Waiting for cables to settle";
    }
    return "";
}

enum class VoicePrompt { None, Unavailable, Pickup, Speak };
constexpr const char* voiceStartHint = "Say: Start set";

enum class PickupPrompt { None, Waiting, Move, Settle };
inline const char* pickupHint(PickupPrompt prompt) {
    switch (prompt) {
        case PickupPrompt::None: return "Waiting for cable readings";
        case PickupPrompt::Waiting: return "Learning start height";
        case PickupPrompt::Move: return "Move to start";
        case PickupPrompt::Settle: return "Movement detected · hold steady";
    }
    return "";
}

struct View {
    Source source = Source::Idle;
    uint32_t warmup = 0;
    uint32_t warmupTarget = ready_workout::calibrationReps;
    uint32_t working = 0;
    // RC31: the trainer reported the top of the next working rep. Home shows
    // working + 1 in grey until the trainer's count confirms it.
    bool pendingRep = false;
    // RC31: no fresh cable reading for a few seconds during a set. The set
    // continues; Home says so instead of stopping.
    bool weakSignal = false;
    Status status = Status::Waiting;
    uint32_t setupSeconds = 0;
    Phase phase = Phase::Idle;
    bool armed = false;
    bool spokenStart = false;
    bool needsDock = false;
    ready_load::View load;
    ready_review::Stats review;
    ready_insight::View insight;             // RC33: live set indicators.
    ready_insight::Summary insightSummary;   // RC33: kept with the finished set.
    bool ended = false;
    const char* interruptedReason = nullptr; // Static text retained in the acknowledged set summary.
    // Set only when the optional five-second detector requested this stop.
    bool stallStopped = false;
    uint32_t endedMs = 0;
    DeckStatus deckStatus = DeckStatus::Waiting;

    bool returningToDeck() const { return phase == Phase::StopSent; }
    // A previous boot left a stop to reconcile on the first trainer connection.
    bool bootStopPending = false;
    VoicePrompt voicePrompt = VoicePrompt::None;
    PickupPrompt pickupPrompt = PickupPrompt::None;
    const char* pickupBlocker = nullptr;
};

struct Counts {
    uint32_t warmup = 0, warmupTarget = 0, working = 0;
    uint32_t top = 0, down = 0;
    bool legacy = false;
    bool pending = false;  // Output only: top of a working rep not yet confirmed.
};

inline uint32_t u16le(const uint8_t* p) {
    return uint32_t(p[0]) | (uint32_t(p[1]) << 8);
}

inline uint32_t u32le(const uint8_t* p) {
    return u16le(p) | (u16le(p + 2) << 16);
}

// Direct REPS notifications, without a UART opcode. Phoenix ProtocolParser.kt
// at 86dff642 treats 6..23 bytes as legacy and permits modern extension bytes.
inline bool decode(const uint8_t* data, std::size_t size, Counts& out) {
    if (!data || size < 6) return false;
    out = Counts{};
    out.legacy = size < 24;
    if (out.legacy) {
        out.top = u16le(data);
        out.down = u16le(data + 4);
    } else {
        out.top = u32le(data);
        out.down = u32le(data + 4);
        out.warmup = u16le(data + 16);
        out.warmupTarget = u16le(data + 18);
        out.working = u16le(data + 20);
    }
    return true;
}

// Completed-rep rules for an open-ended set from Phoenix RepCounterFromMachine
// and its legacy execution-baseline hook. Positions drive Phoenix's animation
// and ROM bars; neither position nor elapsed time earns a completed rep here.
class TrainerCounter {
public:
    TrainerCounter() { latest_.warmupTarget = ready_workout::calibrationReps; }

    void reset() { *this = TrainerCounter{}; }

    // At cutover, Phoenix's execution gate can provide carried direction
    // counters. An ordinary first fresh top increment still counts from zero.
    void establishLegacyCounterBaseline(const Counts& baseline) {
        previousTop_ = baseline.top;
        previousDown_ = baseline.down;
    }

    bool accept(const Counts& packet) {
        if (!packet.legacy && latest_.warmupTarget && packet.warmupTarget) {
            latest_.warmupTarget = packet.warmupTarget;
            if (latest_.warmup > latest_.warmupTarget) latest_.warmup = latest_.warmupTarget;
        }
        latest_.legacy = packet.legacy;
        if (!packet.legacy && !checkedModernCarryover_) {
            checkedModernCarryover_ = true;
            if (latest_.warmupTarget && !latest_.warmup && !packet.warmup && !packet.working &&
                signedCounter(packet.top) > latest_.warmupTarget &&
                signedCounter(packet.down) > latest_.warmupTarget) {
                previousTop_ = packet.top;
                previousDown_ = packet.down;
                return true;
            }
        }

        const uint32_t up = delta(previousTop_, packet.top);
        previousTop_ = packet.top;
        const uint32_t down = delta(previousDown_, packet.down);
        previousDown_ = packet.down;
        const uint32_t workingBefore = latest_.working;
        const bool calibratedBefore = latest_.warmupTarget && latest_.warmup >= latest_.warmupTarget;
        if (packet.legacy) {
            const uint64_t completed = static_cast<uint64_t>(latest_.warmup) + latest_.working;
            const uint32_t remaining = completed < latest_.warmupTarget
                ? static_cast<uint32_t>(latest_.warmupTarget - completed) : 0;
            const uint32_t warmup = up < remaining ? up : remaining;
            latest_.warmup += warmup;
            latest_.working += up - warmup;
        } else {
            if (latest_.warmup < latest_.warmupTarget) {
                if (packet.warmup > latest_.warmup)
                    latest_.warmup = packet.warmup < latest_.warmupTarget ? packet.warmup : latest_.warmupTarget;
                else if (!packet.warmup && !packet.working) {
                    const uint32_t left = latest_.warmupTarget - latest_.warmup;
                    latest_.warmup += up < left ? up : left;
                }
            }
            if (packet.working > latest_.working) {
                if (latest_.warmup < latest_.warmupTarget) latest_.warmup = latest_.warmupTarget;
                latest_.working = packet.working;
            }
            // Phoenix RepCounterFromMachine: an up step after calibration shows a
            // pending working rep; a down step or the trainer's count clears it.
            if (latest_.working > workingBefore || down) latest_.pending = false;
            else if (up && calibratedBefore) latest_.pending = true;
        }
        if (packet.legacy) latest_.pending = false;
        return true;
    }

    Counts latest() const { return latest_; }

private:
    // Phoenix's BLE parser hands these 32-bit fields to Kotlin Int.
    static int64_t signedCounter(uint32_t value) {
        return value <= INT32_MAX ? static_cast<int64_t>(value) : static_cast<int64_t>(value) - (int64_t(1) << 32);
    }

    static uint32_t delta(uint32_t previous, uint32_t current) {
        const int64_t before = signedCounter(previous), after = signedCounter(current);
        if (after >= before) {
            const int64_t difference = after - before;
            if (difference > INT32_MAX) return 0;  // Kotlin Int overflow is a negative delta.
            return difference < 100000 ? static_cast<uint32_t>(difference) : 100000u;
        }
        const int64_t wrap = 65536 - before + after;
        if (before >= 0xff00 && after <= 0xff && wrap > 0 && wrap <= 1000)
            return static_cast<uint32_t>(wrap);
        return 0;
    }

    Counts latest_{};
    uint32_t previousTop_ = 0, previousDown_ = 0;
    bool checkedModernCarryover_ = false;
};
} // namespace ready_reps
