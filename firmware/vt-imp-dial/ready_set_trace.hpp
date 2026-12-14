#pragma once

#include "ready_reps.hpp"

// An optional USB snapshot. No tracing code schedules a Bluetooth operation.
namespace ready_set_trace {
enum class Write { Waiting, Acknowledged, Unconfirmed };
struct Snapshot {
    uint32_t set = 0;
    ready_workout::Selection requested;
    Write write = Write::Waiting;
    uint8_t opcode = 0;
    int romA = -1, romB = -1;
    float wireKg = -1;
    uint32_t repMessages = 0, repAt = 0;
    ready_reps::Counts raw;
    bool haveMonitor = false;
    uint32_t monitorAt = 0;
    vitruvian::CablePositions pos{};
    unsigned leftCentiKg = 0, rightCentiKg = 0;
    ready_reps::Phase phase = ready_reps::Phase::Idle;
    uint32_t warmup = 0, goal = 0, working = 0;
};

inline const char* phaseName(ready_reps::Phase phase) {
    using ready_reps::Phase;
    switch (phase) {
        case Phase::Idle: return "idle";
        case Phase::Countdown: return "countdown";
        case Phase::Starting: return "starting";
        case Phase::Active: return "active";
        case Phase::Stopping: return "stopping";
        case Phase::StopUnknown: return "stop-unconfirmed";
        case Phase::StopSent: return "stop-sent";
        case Phase::StartFailed: return "start-failed";
    }
    return "unknown";
}
} // namespace ready_set_trace
