#pragma once

#include <cstdint>

namespace ready_sleep {

class IdleTimer {
public:
    void activity(uint32_t now) {
        lastActivity_ = now;
        expiredSeconds_ = 0;
    }

    bool expired(uint32_t now, int sleepSeconds) {
        if (sleepSeconds <= 0) {
            expiredSeconds_ = 0;
            return false;
        }
        if (expiredSeconds_ == sleepSeconds) return true;
        // An idle dial may stay unused past the next millis() rollover.
        const uint32_t elapsedSeconds = (now - lastActivity_) / 1000u;
        expiredSeconds_ = elapsedSeconds >= static_cast<uint32_t>(sleepSeconds) ? sleepSeconds : 0;
        return expiredSeconds_ != 0;
    }

private:
    uint32_t lastActivity_ = 0;
    int expiredSeconds_ = 0;
};

}  // namespace ready_sleep
