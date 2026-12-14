#pragma once

#include <cstdint>

namespace ready_voice {
// A callback supplies one word; a listening context can accept several.
enum class Intent : uint8_t { None = 0, Start = 1, Stop = 2, End = Stop, Either = 3,
                              Pause = 4, Repeat = 8, Lap = 16, Reset = 32, Resume = 64 };
constexpr Intent operator|(Intent a, Intent b) {
    return static_cast<Intent>(static_cast<uint8_t>(a) | static_cast<uint8_t>(b));
}
constexpr bool allows(Intent mask, Intent word) {
    const auto bit = static_cast<uint8_t>(word);
    return bit && bit <= static_cast<uint8_t>(Intent::Resume) && !(bit & (bit - 1)) &&
           (static_cast<uint8_t>(mask) & bit);
}
enum class Destination { Trainer, Timer, Stopwatch, Preview };
constexpr bool isClock(Destination dest) {
    return dest == Destination::Timer || dest == Destination::Stopwatch;
}

struct Context {
    Intent allowed = Intent::None;
    uint32_t generation = 0;
    Destination destination = Destination::Trainer;
};
} // namespace ready_voice
