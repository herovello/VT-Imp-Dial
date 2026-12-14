#pragma once

#include "ready_workout.hpp"
#include <algorithm>
#include <cstdlib>

namespace ready_relative {

using vitruvian::CablePositions;

inline int distance(CablePositions a, CablePositions b) {
    return std::max(std::abs(a.leftMm - b.leftMm), std::abs(a.rightMm - b.rightMm));
}

// The stored park is a reference for intent, never a substitute for the
// physical deck. A detector belongs to one connection with one trainer.
class Pickup {
public:
    enum class Stage { Learning, Resting, Moved };
    Stage stage() const { return stage_; }
    bool departsNativeDeck(CablePositions p) const {
        const bool fromOrigin = std::abs(park_.leftMm) < 50 && std::abs(park_.rightMm) < 50;
        return known() && fromOrigin && p.leftMm > -50 && p.rightMm > -50 &&
               (p.leftMm - park_.leftMm > 100 || p.rightMm - park_.rightMm > 100);
    }
    bool known() const { return stage_ != Stage::Learning; }
    bool atPark(CablePositions p) const { return known() && distance(p, park_) <= 25; }
    bool atSeparateDeck(CablePositions p, bool nativeDocked) const {
        return nativeDocked && separateFromDeck() && !atPark(p);
    }
    unsigned participatingSides(CablePositions p) const {
        if (!known()) return 0;
        return (std::abs(p.leftMm - park_.leftMm) >= 50 ? 1u : 0u) |
               (std::abs(p.rightMm - park_.rightMm) >= 50 ? 2u : 0u);
    }
    unsigned departureSides() const { return departureSides_; }
    CablePositions extensionFromPark(CablePositions p, unsigned sides) const {
        return {(sides & 1) ? std::abs(p.leftMm - park_.leftMm) : 0,
                (sides & 2) ? std::abs(p.rightMm - park_.rightMm) : 0};
    }
    bool separateFromDeck() const { return known() && (park_.leftMm > 150 || park_.rightMm > 150); }

    void relearn() { *this = Pickup{}; }
    void resumeLearning(const ready_workout::StartingPose& measuredHold) { hold_ = measuredHold; }
    CablePositions park() const { return park_; }
    void adoptRest(CablePositions park, CablePositions sample, uint32_t stamp, uint32_t now) {
        relearn();
        park_ = park;
        stage_ = Stage::Resting;
        haveMotionSample_ = true;
        lastMotion_ = sample;
        motionStamp_ = stamp;
        motionAt_ = now;
    }

    // Phoenix's auto-start uses >200 mm/s sustained for 200 ms on the same
    // cable. Require a real position change outside the marked rack as well.
    bool earlyPickup(CablePositions p, const uint8_t* frame, uint32_t now) {
        if (stage_ != Stage::Resting && stage_ != Stage::Moved) {
            haveMotionSample_ = false;
            leftRun_ = rightRun_ = {};
            return false;
        }
        const uint32_t stamp = uint32_t(frame[0]) | (uint32_t(frame[1]) << 8) |
                               (uint32_t(frame[2]) << 16) | (uint32_t(frame[3]) << 24);
        const uint32_t dt = stamp - motionStamp_;
        unsigned moved = 0;
        if (haveMotionSample_ && dt > 0 && dt <= 200 && now - motionAt_ <= 200) {
            if (leftRun_.sample(p.leftMm, lastMotion_.leftMm, park_.leftMm, frame + 6, now, dt)) moved |= 1;
            if (rightRun_.sample(p.rightMm, lastMotion_.rightMm, park_.rightMm, frame + 12, now, dt)) moved |= 2;
        } else {
            leftRun_ = rightRun_ = {};
        }
        haveMotionSample_ = true;
        lastMotion_ = p;
        motionStamp_ = stamp;
        motionAt_ = now;
        if (!moved) return false;
        departureSides_ |= moved;
        stage_ = Stage::Moved;
        return true;
    }

    bool observe(CablePositions p, bool slow, uint32_t now) {
        if (stage_ == Stage::Learning) {
            if (!slow) hold_ = {};
            else if (hold_.observe(p, now)) {
                park_ = p;
                stage_ = Stage::Resting;
                hold_ = {};
            }
            return false;
        }
        if (stage_ == Stage::Resting) {
            const unsigned nowAway = participatingSides(p);
            if (!nowAway) {
                leaving_ = false;
                departureSides_ = 0;
            } else if (!leaving_ || !(departureSides_ & nowAway)) {
                leaving_ = true;
                departureSides_ = nowAway;
                leftAt_ = now;
            } else {
                departureSides_ &= nowAway;
                if (now - leftAt_ >= 80) {
                    leaving_ = false;
                    stage_ = Stage::Moved;
                    hold_ = {};
                }
            }
        }
        if (stage_ != Stage::Moved) return false;
        if (atPark(p)) {
            stage_ = Stage::Resting;
            departureSides_ = 0;
            hold_ = {};
        } else if (!slow) hold_ = {};
        else return hold_.observe(p, now, ready_workout::motionSettleMs);
        return false;
    }

    const ready_workout::StartingPose& settledPose() const { return hold_; }

private:
    struct MotionRun {
        bool active = false, lifted = false;
        uint32_t liftedAt = 0;
        int from = 0, direction = 0;
        uint32_t since = 0;

        bool sample(int p, int previous, int park, const uint8_t* velocity, uint32_t now, uint32_t dt) {
            const int raw = int(velocity[0]) + 256 * int(velocity[1]);
            const int speed = raw >= 32768 ? raw - 65536 : raw;
            const int delta = p - previous;
            const int sign = delta > 0 ? 1 : delta < 0 ? -1 : (speed >= 0 ? 1 : -1);
            const bool fast = std::abs(speed) > 200 || uint32_t(std::abs(delta)) * 1000u > 200u * dt;
            // A single quick lift can finish between monitor reads. Preserve
            // that edge while the same cable remains displaced for 200 ms.
            const int travel = std::abs(p - park);
            if (travel < 100) lifted = false;
            else if (!lifted && std::abs(previous - park) < 100 && fast) {
                lifted = true;
                liftedAt = now;
            }
            if (lifted && now - liftedAt >= 200) return true;
            const bool returning = std::abs(p - park) <= 25 && std::abs(p - park) <= std::abs(previous - park);
            if (!fast || returning) {
                active = false;
                return false;
            }
            if (!active || sign != direction) {
                active = true;
                direction = sign;
                since = now;
                from = previous;
            }
            return now - since >= 200 && std::abs(p - park) > 25 &&
                   std::abs(p - from) >= 8 && std::abs(delta) >= 2;
        }
    };

    Stage stage_ = Stage::Learning;
    CablePositions park_{};
    ready_workout::StartingPose hold_;
    bool leaving_ = false;
    uint32_t leftAt_ = 0;
    unsigned departureSides_ = 0;
    MotionRun leftRun_, rightRun_;
    CablePositions lastMotion_{};
    uint32_t motionStamp_ = 0, motionAt_ = 0;
    bool haveMotionSample_ = false;
};
} // namespace ready_relative
