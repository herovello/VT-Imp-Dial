#pragma once

#include "ready_relative_pickup.hpp"
#include <cstdint>
#include <type_traits>

namespace ready_pickup_report {
enum class Stage : uint8_t { Learning, Ready, Moved, Countdown, Starting };
enum class Reason : uint8_t {
    Learned, Moved, Hold, Fast, Returned, Deck, Tension, Invalid, Timeout,
    Discontinuous, Disabled, Selection, VoiceSettings, Touch, VoiceStop, Disconnected, Reconfirmed, CheckFailed
};

inline Stage stageOf(ready_relative::Pickup::Stage stage) {
    using S = ready_relative::Pickup::Stage;
    if (stage == S::Resting) return Stage::Ready;
    if (stage == S::Moved) return Stage::Moved;
    return Stage::Learning;
}
inline const char* name(Stage stage) {
    switch (stage) {
    case Stage::Learning: return "Learning start height";
    case Stage::Ready: return "Move to start";
    case Stage::Moved: return "Movement detected";
    case Stage::Countdown: return "Countdown";
    case Stage::Starting: return "Starting";
    }
    return "unknown";
}
inline const char* name(Reason reason) {
    switch (reason) {
    case Reason::Learned: return "starting height learned";
    case Reason::Reconfirmed: return "starting height confirmed after late reading";
    case Reason::CheckFailed: return "could not confirm starting height after late reading";
    case Reason::Moved: return "cable moved away from starting height";
    case Reason::Hold: return "steady hold confirmed";
    case Reason::Fast: return "pickup motion confirmed";
    case Reason::Returned: return "returned to starting height";
    case Reason::Deck: return "returned to physical deck";
    case Reason::Tension: return "resting tension changed";
    case Reason::Invalid: return "invalid cable reading";
    case Reason::Timeout: return "cable readings timed out";
    case Reason::Discontinuous: return "cable reading discontinuity";
    case Reason::Disabled: return "pickup disabled";
    case Reason::Selection: return "workout selection changed";
    case Reason::VoiceSettings: return "voice settings changed";
    case Reason::Touch: return "canceled on dial";
    case Reason::VoiceStop: return "voice Stop";
    case Reason::Disconnected: return "Bluetooth disconnected";
    }
    return "unknown";
}

struct Event {
    uint32_t number = 0, previousSet = 0;
    int16_t leftMm = -1, rightMm = -1;
    Stage from = Stage::Learning, to = Stage::Learning;
    Reason reason = Reason::Learned;
    bool valid() const {
        return from <= Stage::Starting && to <= Stage::Starting && reason <= Reason::CheckFailed &&
               ((leftMm == -1 && rightMm == -1) || (leftMm >= 0 && rightMm >= 0));
    }
};

struct Saved {
    uint32_t version = 1;
    Event latest, reset;
    bool valid() const { return version == 1 && latest.valid() && reset.valid(); }
    void record(Stage from, Stage to, Reason reason, uint32_t previousSet,
                vitruvian::CablePositions travel, bool isReset) {
        auto number = latest.number + 1;
        latest = {number ? number : 1u, previousSet,
                  static_cast<int16_t>(travel.leftMm), static_cast<int16_t>(travel.rightMm), from, to, reason};
        if (isReset) reset = latest;
    }
};
static_assert(std::is_trivially_copyable<Saved>::value && sizeof(Saved) <= 48,
              "Keep both motion pickup records in a small atomic snapshot");

template<class Output>
inline void print(Output& out, const char* label, const Event& e) {
    if (!e.number) { out.printf("%s: none recorded\n", label); return; }
    out.printf("%s: %s -> %s\nReason: %s\n", label, name(e.from), name(e.to), name(e.reason));
    out.printf("Pickup event: %lu\nlast set number already recorded: %lu\n",
               static_cast<unsigned long>(e.number), static_cast<unsigned long>(e.previousSet));
    if (e.leftMm >= 0)
        out.printf("Distance from learned height L/R: %d/%d mm\n", int(e.leftMm), int(e.rightMm));
}
} // namespace ready_pickup_report
