#pragma once

#include <algorithm>
#include <array>
#include <cstdint>

namespace ready_bench {

constexpr uint32_t durationMs = 30000;
constexpr uint32_t lockTimeoutMs = 120000;

enum class State { Idle, Running, Complete, Interrupted };

inline const char* stateName(State state) {
    switch (state) {
        case State::Running: return "running";
        case State::Complete: return "complete";
        case State::Interrupted: return "interrupted";
        default: return "idle";
    }
}

struct Window {
    State state = State::Idle;
    const char* reason = nullptr;
    int rssi = 0;
    unsigned interval = 0, latency = 0, mtu = 0;
    bool timing = false;
    uint32_t started = 0, elapsed = 0, lastStamp = 0, lastFresh = 0;
    unsigned reads = 0, fresh = 0, invalid = 0, duplicates = 0, backwards = 0;
    unsigned longGaps = 0;
    uint32_t maxRead = 0, maxGap = 0, maxTrainerGap = 0;
    std::array<unsigned, 5> histogram{}; // <=100, <=250, <=500, <=750, >750 ms

    void interrupt(const char* why, uint32_t now) {
        if (state != State::Running) return;
        state = State::Interrupted;
        reason = why;
        if (timing) elapsed = now - started;
    }

    void observe(uint32_t now, uint32_t readMs, bool valid, uint32_t stamp, uint32_t maxGapMs) {
        ++reads;
        elapsed = now - started;
        maxRead = std::max(maxRead, readMs);
        const unsigned bucket = readMs <= 100 ? 0 : readMs <= 250 ? 1 : readMs <= 500 ? 2 :
                                readMs <= 750 ? 3 : 4;
        ++histogram[bucket];
        if (!valid) { ++invalid; return; }
        if (fresh) {
            const uint32_t deviceGap = stamp - lastStamp;
            if (!deviceGap) { ++duplicates; return; }
            if (deviceGap >= 0x80000000u) { ++backwards; return; }
            maxTrainerGap = std::max(maxTrainerGap, deviceGap);
            const uint32_t hostGap = now - lastFresh;
            maxGap = std::max(maxGap, hostGap);
            if (hostGap > maxGapMs) ++longGaps;
        }
        lastStamp = stamp;
        lastFresh = now;
        ++fresh;
    }
};

struct Session {
    std::array<Window, 2> windows;
    unsigned current = 0; // 1 or 2 while the bench owns pickup.
    uint32_t lastActivity = 0;
};

template<class Output>
inline void print(Output& out, const Session& session) {
    for (unsigned i = 0; i < session.windows.size(); ++i) {
        const auto& w = session.windows[i];
        out.printf("Window: %u\nState: %s\n", i + 1, stateName(w.state));
        if (w.reason) out.printf("Reason: %s\n", w.reason);
        if (w.state == State::Idle) continue;
        out.printf("Elapsed: %lu ms\nMonitor reads: %u\nFresh readings: %u\n", static_cast<unsigned long>(w.elapsed), w.reads, w.fresh);
        out.printf("Invalid frames: %u\nDuplicate timestamps: %u\nBackwards timestamps: %u\n", w.invalid, w.duplicates, w.backwards);
        out.printf("Longest read: %lu ms\n", static_cast<unsigned long>(w.maxRead));
        out.printf("Read counts (<=100/101-250/251-500/501-750/>750 ms): %u/%u/%u/%u/%u\n",
                   w.histogram[0], w.histogram[1], w.histogram[2], w.histogram[3], w.histogram[4]);
        out.printf("Fresh host gaps over 750 ms: %u\nLongest fresh host gap: %lu ms\nLongest trainer timestamp gap: %lu ms\n",
                   w.longGaps, static_cast<unsigned long>(w.maxGap), static_cast<unsigned long>(w.maxTrainerGap));
        if (w.fresh)
            out.printf("Time after last fresh reading: %lu ms\n", static_cast<unsigned long>(w.elapsed - (w.lastFresh - w.started)));
        if (w.rssi != 0 && w.rssi >= -127 && w.rssi <= 20) out.printf("RSSI: %d dBm\n", w.rssi);
        else out.println("RSSI: unavailable");
        if (w.interval) {
            out.printf("Connection interval: %u units of 1.25 ms\nPeripheral latency: %u intervals\n", w.interval, w.latency);
        } else out.println("Connection interval and peripheral latency: unavailable");
        if (w.mtu) out.printf("MTU: %u bytes\n", w.mtu);
        else out.println("MTU: unavailable");
    }
}

} // namespace ready_bench
