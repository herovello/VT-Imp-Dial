#pragma once

#include "ready_bluetooth_ui.hpp"
#include "ready_modes.hpp"
#include "ready_set_trace.hpp"
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <type_traits>

namespace ready_set_report {

constexpr char storageKey[] = "last-set-v1";
constexpr uint32_t unknown = UINT32_MAX;

enum class Cause : uint8_t {
    None, InvalidReading, TimedOut, Discontinuity, Disconnected, StartUnconfirmed,
    VoiceStop, TouchStop, Rerack, TimedStall, Deload, ReturnedToRest,
    PickupDisabled, SelectionChanged, VoiceSettingsChanged, StartPoseLost, StorageFailed, Restarted,
    StopAtTop, SpeedLoss  // RC34
};
inline const char* causeName(Cause cause) {
    switch (cause) {
    case Cause::None: return "no end recorded yet";
    case Cause::InvalidReading: return "invalid cable reading";
    case Cause::TimedOut: return "cable readings timed out";
    case Cause::Discontinuity: return "cable reading discontinuity";
    case Cause::Disconnected: return "Bluetooth disconnected";
    case Cause::StartUnconfirmed: return "start write unconfirmed";
    case Cause::VoiceStop: return "voice Stop";
    case Cause::TouchStop: return "touch End set";
    case Cause::Rerack: return "returned to physical deck";
    case Cause::TimedStall: return "timed stall";
    case Cause::Deload: return "trainer deload";
    case Cause::ReturnedToRest: return "returned to rest";
    case Cause::PickupDisabled: return "pickup disabled";
    case Cause::SelectionChanged: return "workout selection changed";
    case Cause::VoiceSettingsChanged: return "voice settings changed";
    case Cause::StartPoseLost: return "starting position lost";
    case Cause::StorageFailed: return "recovery storage write failed";
    case Cause::Restarted: return "no end recorded before restart";
    case Cause::StopAtTop: return "Stop at top: rep target reached";
    case Cause::SpeedLoss: return "Speed auto-end: 2 reps 20% slower";
    }
    return "unknown";
}
enum class Write : uint8_t { NoResult, Acknowledged, Unconfirmed };
inline const char* writeName(Write value) {
    switch (value) {
    case Write::NoResult: return "no result recorded";
    case Write::Acknowledged: return "acknowledged";
    case Write::Unconfirmed: return "unconfirmed";
    }
    return "unknown";
}
enum Flag : uint8_t { DeckRequired = 1, MissedStopAck = 2, LostConnection = 4, ManualRetry = 8, Cleared = 16, RebootRecovery = 32 };

// RC27 persisted this exact layout.
struct RecordV1 {
    uint32_t number = 0, elapsedMs = unknown, warmup = unknown, working = unknown;
    uint32_t priorSampleAge = unknown, frameBytes = unknown;
    char firmware[8]{};
    uint8_t mode = 0, spoken = 0, stallSeconds = 0, warmupGoal = 0, attempts = 0, flags = 0;
    uint8_t shortReadsSkipped = 0;
    Cause cause = Cause::None;
    ready_reps::Phase phase = ready_reps::Phase::Starting;
    Write start = Write::NoResult, stop = Write::NoResult;

    bool valid() const {
        if (!number) return true;
        const char* end = static_cast<const char*>(std::memchr(firmware, 0, sizeof(firmware)));
        if (!end || end == firmware) return false;
        for (const char* c = firmware; c != end; ++c)
            if (static_cast<unsigned char>(*c) < 32 || static_cast<unsigned char>(*c) > 126) return false;
        return (mode < ready_modes::kCount && spoken <= 1 &&
            cause <= Cause::Restarted && phase >= ready_reps::Phase::Idle &&
            phase <= ready_reps::Phase::StartFailed && start <= Write::Unconfirmed &&
            stop <= Write::Unconfirmed && flags < 64);
    }
    bool interrupted() const {
        return (flags & (DeckRequired | MissedStopAck | LostConnection | ManualRetry)) ||
               cause == Cause::Restarted || cause == Cause::StorageFailed ||
               cause == Cause::StartUnconfirmed || cause == Cause::InvalidReading ||
               cause == Cause::TimedOut || cause == Cause::Discontinuity || cause == Cause::Disconnected;
    }
};

template<class PreviousRecord>
struct LegacySaved {
    uint32_t version;
    PreviousRecord latest, interrupted;
};

struct GapTiming {
    uint32_t insideReadsMs = unknown, finalReadMs = unknown;
    uint32_t trainerAdvanceMs = unknown, duplicates = unknown;
};

// Accumulate across duplicate or invalid responses. A fresh position ends the
// previous window even when its timestamp is too late for the workout watchdog.
struct MonitorWindow {
    GapTiming observe(uint32_t now, uint32_t previousFreshAt, uint32_t previousStamp,
                      bool valid, uint32_t stamp, bool fresh, uint32_t readMs) {
        GapTiming result;
        result.finalReadMs = readMs;
        if (seeded && previousFreshAt == freshAt && previousStamp == freshStamp) {
            const uint32_t age = now - freshAt;
            const uint32_t duration = readMs == unknown ? 0 : readMs;
            if (insideMs <= age && duration <= age - insideMs) {
                insideMs += duration;
                result.insideReadsMs = insideMs;
            }
            if (valid) {
                const uint32_t advance = stamp - freshStamp;
                if (advance < 0x80000000u) result.trainerAdvanceMs = advance;
                if (advance == 0 && repeats < unknown - 1) ++repeats;
            }
            result.duplicates = repeats;
        }
        if (fresh) {
            seeded = true;
            freshAt = now;
            freshStamp = stamp;
            repeats = insideMs = 0;
        }
        return result;
    }
private:
    bool seeded = false;
    uint32_t freshAt = 0, freshStamp = 0, insideMs = 0, repeats = 0;
};

// RC28 and RC29 used the same gap fields.
struct RecordV2 : RecordV1 {
    GapTiming gap;
};

struct Record : RecordV2 {
    uint32_t finalReadRepNotifications = unknown;
};

// Keep latest and latest interrupted together in one NVS blob. Readers can never
// see two slots from opposite sides of a replacement. No audio or raw BLE stream.
struct Saved {
    uint32_t version = 3;
    Record latest, interrupted;
    bool valid() const { return version == 3 && latest.valid() && interrupted.valid(); }

    template<class Storage>
    bool load(Storage& storage) {
        const auto length = storage.getBytesLength(storageKey);
        if (length == sizeof(*this))
            return storage.getBytes(storageKey, this, length) == length && valid();
        if (length == sizeof(LegacySaved<RecordV2>)) return loadLegacy<RecordV2>(storage, 2);
        if (length == sizeof(LegacySaved<RecordV1>)) return loadLegacy<RecordV1>(storage, 1);
        return false;
    }

private:
    template<class PreviousRecord, class Storage>
    bool loadLegacy(Storage& storage, uint32_t expectedVersion) {
        LegacySaved<PreviousRecord> old{};
        if (storage.getBytes(storageKey, &old, sizeof(old)) != sizeof(old) || old.version != expectedVersion ||
            !old.latest.valid() || !old.interrupted.valid()) return false;
        *this = Saved{};
        static_cast<PreviousRecord&>(latest) = old.latest;
        static_cast<PreviousRecord&>(interrupted) = old.interrupted;
        return true;
    }
};
static_assert(std::is_trivially_copyable<Saved>::value && sizeof(Saved) <= 144,
              "Set diagnostic must remain a small, single NVS record");

template<class Output>
inline void printRecord(Output& out, const Record& r) {
    out.printf("Set: %lu (%s)\n", static_cast<unsigned long>(r.number), r.firmware);
    out.printf("Mode: %s\nStart: %s\n", ready_modes::name(r.mode), r.spoken ? "voice" : "motion");
    if (r.stallSeconds) out.printf("Stall setting: %u s\n", unsigned(r.stallSeconds));
    else out.println("Stall setting: trainer default");
    out.printf("Start acknowledgment: %s\nEnd trigger: %s\n", writeName(r.start), causeName(r.cause));
    out.printf("Phase at last checkpoint: %s\n", ready_set_trace::phaseName(r.phase));
    if (r.elapsedMs != unknown) out.printf("Time from start request to trigger: %lu ms\n", static_cast<unsigned long>(r.elapsedMs));
    if (r.warmup == unknown) out.println("Warmup reps: unknown\nWorking reps: unknown");
    else out.printf("Warmup reps: %lu/%u\nWorking reps: %lu\n",
                    static_cast<unsigned long>(r.warmup), unsigned(r.warmupGoal), static_cast<unsigned long>(r.working));
    if (r.priorSampleAge != unknown)
        out.printf("Previous fresh cable reading: %lu ms before trigger\n", static_cast<unsigned long>(r.priorSampleAge));
    if (r.frameBytes != unknown)
        out.printf("Cable reading at trigger: %lu bytes\n", static_cast<unsigned long>(r.frameBytes));
    if (r.gap.insideReadsMs != unknown && r.priorSampleAge != unknown && r.gap.insideReadsMs <= r.priorSampleAge) {
        out.printf("Time inside cable reads: %lu ms\n", static_cast<unsigned long>(r.gap.insideReadsMs));
        out.printf("Time outside cable reads: %lu ms\n", static_cast<unsigned long>(r.priorSampleAge - r.gap.insideReadsMs));
    }
    if (r.gap.finalReadMs != unknown)
        out.printf("Final cable read: %lu ms\n", static_cast<unsigned long>(r.gap.finalReadMs));
    if (r.finalReadRepNotifications != unknown)
        out.printf("Rep notifications during final cable read: %lu\n", static_cast<unsigned long>(r.finalReadRepNotifications));
    if (r.gap.duplicates != unknown) {
        if (r.gap.trainerAdvanceMs == unknown) out.println("Trainer timestamp advance: unknown");
        else out.printf("Trainer timestamp advance: %lu ms\n", static_cast<unsigned long>(r.gap.trainerAdvanceMs));
        out.printf("Duplicate timestamps in gap: %lu\n", static_cast<unsigned long>(r.gap.duplicates));
    }
    out.printf("Stop acknowledgment: %s\nStop attempts: %u\n", writeName(r.stop), unsigned(r.attempts));
    out.printf("Physical deck required: %s\n", (r.flags & DeckRequired) ? "yes" :
               (r.cause == Cause::None || r.cause == Cause::Restarted) ? "unknown" : "no");
    out.printf("Short cable readings skipped: %u\n", unsigned(r.shortReadsSkipped));
    if (r.flags & RebootRecovery) out.println("Dial restarted with cable recovery pending.");
    if (r.flags & LostConnection) out.println("Bluetooth disconnected during set or recovery.");
    if (r.flags & MissedStopAck) out.println("At least one stop attempt was unconfirmed.");
    if (r.flags & ManualRetry) out.println("Manual stop retry requested.");
    if (r.flags & Cleared) out.println("Cable release verified by dial.");
}
} // namespace ready_set_report
