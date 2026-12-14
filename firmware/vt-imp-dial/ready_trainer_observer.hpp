#pragma once

#include "ready_reps.hpp"

namespace ready_reps {

// A BLE subscription outlives individual handle pickups. Use docked packets
// as a boundary reference so an old total cannot replace the current preview.
class TrainerObserver {
public:
    void resetConnection() { *this = TrainerObserver{}; }

    void beginPickup() {
        active_ = true;
        counter_.reset();
        boundary_ = Boundary::Unknown;
        if (havePrevious_) {
            // Docked direction counters can carry over. The old set's reported
            // ROM target does not describe the new workout we are starting.
            Counts docked = previous_;
            docked.warmupTarget = 0;
            useBaseline(docked);
            if (boundary_ == Boundary::Current && !docked.legacy)
                boundary_ = Boundary::DockedBaseline;
        }
    }

    void endPickup() {
        active_ = false;
        counter_.reset();
    }

    Counts latest() const { return counter_.latest(); }
    bool active() const { return active_; }

    // Called for every decoded packet, including while resting. Only a newly
    // credited rep in this pickup should change the displayed count source.
    bool observe(const Counts& packet) {
        const Counts before = counter_.latest();
        if (active_ && havePrevious_ && previous_.legacy != packet.legacy) {
            // An unexpected format change must not erase an established count.
            if (before.warmup || before.working) return false;
            boundary_ = Boundary::Unknown;
            counter_.reset();
        }
        const Counts previous = previous_;
        previous_ = packet;
        havePrevious_ = true;
        if (!active_) return false;

        if (boundary_ == Boundary::DockedBaseline) {
            // An exact repeat of the docked reading can arrive while the
            // start write is in flight. It cannot tell us the new ROM target.
            if (!packet.warmup && !packet.working && packet.top == previous.top &&
                packet.down == previous.down && packet.warmupTarget == previous.warmupTarget) return false;
            boundary_ = Boundary::Current;
        } else if (boundary_ == Boundary::Unknown) {
            if ((packet.legacy && packet.top > 1) ||
                (!packet.legacy && (packet.warmup > 1 || packet.working ||
                 (!packet.warmup && (packet.top > 1 || packet.down > 1))))) {
                useBaseline(packet);
                return false;
            }
            boundary_ = Boundary::Current;
        } else if (boundary_ == Boundary::PreviousSet) {
            // A machine may repeat or finish publishing an old modern set
            // after the next pickup. Wait for its calibration to start over.
            if (!packet.warmup && !packet.working) {
                useBaseline(packet);
                return false;
            }
            // When the previous set stopped on calibration rep one, the
            // freshly requested goal can distinguish two otherwise identical
            // first-rep reports even if the trainer omits a zero-count frame.
            const bool newGoal = packet.warmupTarget == ready_workout::calibrationReps &&
                                 previous.warmupTarget && previous.warmupTarget != packet.warmupTarget;
            if (packet.working || packet.warmup != 1 ||
                (!previous.working && previous.warmup <= 1 && !newGoal)) return false;
            boundary_ = Boundary::Current;
        }

        counter_.accept(packet);
        const Counts after = counter_.latest();
        return after.warmup > before.warmup || after.working > before.working;
    }

private:
    enum class Boundary { Unknown, PreviousSet, DockedBaseline, Current };

    void useBaseline(const Counts& packet) {
        if (!packet.legacy && (packet.warmup || packet.working)) {
            boundary_ = Boundary::PreviousSet;
            return;
        }
        // Seed the raw directional baseline even for a modern zero-calibration
        // frame; Phoenix can derive missing warmups from subsequent top deltas.
        counter_.establishLegacyCounterBaseline(packet);
        counter_.accept(packet);
        boundary_ = Boundary::Current;
    }

    TrainerCounter counter_;
    Counts previous_{};
    Boundary boundary_ = Boundary::Unknown;
    bool havePrevious_ = false;
    bool active_ = false;
};

} // namespace ready_reps
