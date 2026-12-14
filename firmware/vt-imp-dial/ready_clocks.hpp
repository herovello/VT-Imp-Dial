#pragma once
#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <memory>
#include <new>

namespace ready_clocks {
enum class State : uint8_t { Ready, Running, Paused, Finished };
enum class Command : uint8_t { Start, Stop, Pause, Repeat, Lap, Reset };

constexpr int minSeconds = 1, maxSeconds = 5999;
// RC32: the Timer's countdown ring moves in 720 steps, sampled 8 times a second.
constexpr int ringSteps = 720;
constexpr uint32_t sampleMs = 125;

// RC34: the Stopwatch ring fills once a minute, sampled 8 times a second,
// starting empty at 12 o'clock each minute.
inline int watchProgress(uint64_t elapsedMs) {
    const uint32_t intoMinute = uint32_t(elapsedMs % 60000);
    return int(intoMinute / sampleMs * sampleMs * uint64_t(ringSteps) / 60000);
}

inline int timerProgress(uint32_t remainingMs, int durationSeconds) {
    const uint32_t durationMs = uint32_t(durationSeconds > 0 ? durationSeconds : 1) * 1000;
    if (remainingMs >= durationMs) return ringSteps;
    const uint32_t samples = (durationMs - remainingMs) / sampleMs;
    const uint32_t total = durationMs / sampleMs;
    return ringSteps - int(uint64_t(samples) * ringSteps / (total ? total : 1));
}
constexpr std::array<int,3> defaults{30,60,90};
constexpr const char* presetKeys[] = {"timer-preset-1","timer-preset-2","timer-preset-3"};
constexpr unsigned visibleLaps = 3;
constexpr unsigned maxLaps = 1024;

struct Clocks {
    State timer = State::Ready, watch = State::Ready;
    int duration = 90;
    uint32_t remainingMs = 90000;
    uint64_t elapsedMs = 0, lastLapAt = 0;
    unsigned laps = 0, topLap = 0;
    bool lapFull = false;
    std::array<int,3> presets = defaults;
    uint32_t updated = 0;

    // Called even off-page: unsigned deltas cross millis() rollover, while the
    // 64-bit stopwatch can span more than one rollover.
    bool advance(uint32_t now) {
        const uint32_t delta = now - updated;
        updated = now;
        if (watch == State::Running) elapsedMs += delta;
        if (timer != State::Running) return false;
        if (delta < remainingMs) {
            remainingMs -= delta;
            return false;
        }
        remainingMs = 0;
        timer = State::Finished;
        return true;
    }

    void select(int seconds) {
        duration = std::max(minSeconds,std::min(maxSeconds,seconds));
        remainingMs = uint32_t(duration) * 1000;
        timer = State::Ready;
    }
    bool timerCommand(Command cmd) {
        switch (cmd) {
        case Command::Start:
            if (timer != State::Ready && timer != State::Paused) return false;
            timer = State::Running; return true;
        case Command::Repeat:
            if (timer != State::Finished) return false;
            remainingMs = uint32_t(duration) * 1000;
            timer = State::Running; return true;
        case Command::Pause:
            if (timer != State::Running) return false;
            timer = State::Paused; return true;
        case Command::Reset:
            if (timer != State::Paused && timer != State::Finished) return false;
            select(duration); return true;
        case Command::Stop:
            if (timer != State::Running && timer != State::Paused) return false;
            select(duration); return true;
        default: return false;
        }
    }
    // Lap numbers are one-based. The owner can browse any three adjacent splits.
    uint64_t lapTime(unsigned number) const {
        if (!number || number > laps) return 0;
        const unsigned i = number - 1;
        return lapBlocks[i / blockSize][i % blockSize];
    }

    bool scrollLaps(int direction) {
        if (laps <= visibleLaps || !direction) return false;
        const unsigned previous = topLap;
        topLap = direction > 0 ? std::min(laps, topLap + 1) : std::max(visibleLaps, topLap - 1);
        return previous != topLap;
    }

    bool recordLap(uint64_t atElapsedMs) {
        if (watch != State::Running || laps == maxLaps ||
            atElapsedMs < lastLapAt || atElapsedMs > elapsedMs) return false;
        if (laps % blockSize == 0) {
            auto& block = lapBlocks[laps / blockSize];
            block.reset(new (std::nothrow) uint64_t[blockSize]);
            if (!block) {
                lapFull = true;
                return false;
            }
        }
        lapBlocks[laps / blockSize][laps % blockSize] = atElapsedMs - lastLapAt;
        lastLapAt = atElapsedMs;
        ++laps;
        topLap = laps;
        lapFull = laps == maxLaps;
        return true;
    }

    bool watchCommand(Command cmd) {
        switch (cmd) {
        case Command::Start:
            if (watch == State::Running) return false;
            watch = State::Running; return true;
        case Command::Stop:
            if (watch != State::Running) return false;
            watch = State::Paused; return true;
        case Command::Lap:
            return recordLap(elapsedMs);
        case Command::Reset:
            if (watch != State::Paused) return false;
            watch = State::Ready;
            elapsedMs = lastLapAt = 0;
            for (auto& block : lapBlocks) block.reset();
            laps = topLap = 0;
            lapFull = false;
            return true;
        default: return false;
        }
    }

private:
    // Allocate 256 bytes on the first lap and each additional 32 laps.
    // Fixed blocks keep recording and scrolling independent of session length.
    static constexpr unsigned blockSize = 32;
    std::array<std::unique_ptr<uint64_t[]>, maxLaps / blockSize> lapBlocks{};
};

inline void formatTime(char* out, size_t size, uint64_t seconds, bool hours) {
    const unsigned s = seconds % 60, m = seconds / 60 % 60;
    if (hours && seconds >= 3600) {
        std::snprintf(out,size,"%llu:%02u:%02u",(unsigned long long)(seconds/3600),m,s);
    } else std::snprintf(out,size,"%llu:%02u",(unsigned long long)(seconds/60),s);
}

struct View {
    const char* voiceFeedback = nullptr;
    State state = State::Ready;
    uint64_t seconds = 0;
    unsigned topLap = 0;
    std::array<uint64_t,visibleLaps> lapRowsMs{};
    bool lapFull = false;
    int duration = 90;
    int pressX = -1, pressY = 0;  // Center X and top Y of the held control's underline.
    int progress = ringSteps;     // RC32: Timer ring, full at Ready, empty when finished.
                                  // RC34: Stopwatch ring, one fill per minute.
    bool showPresets = true;
    int selectedPreset = -1, justSaved = -1;
    std::array<int,3> presets = defaults;

    bool controlsDiffer(const View& v) const {
        return state != v.state || showPresets != v.showPresets || selectedPreset != v.selectedPreset ||
               justSaved != v.justSaved || topLap != v.topLap || lapRowsMs != v.lapRowsMs ||
               lapFull != v.lapFull || presets != v.presets;
    }
};
}  // namespace ready_clocks
