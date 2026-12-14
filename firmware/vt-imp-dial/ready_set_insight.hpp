#pragma once

#include <cstdint>
#include <cstdlib>
#include <initializer_list>

// RC33 set insight: range of motion, short reps, loading, slowing and
// left/right balance. Pure bookkeeping on the monitor samples the Bluetooth
// worker already reads. Nothing here sends anything to the trainer, and
// nothing here credits a rep: the trainer's own counter stays in charge.
namespace ready_insight {

// RC34: velocity loss as Phoenix measures it (BiomechanicsEngine, VelocityLossBaseline):
// each counted rep's mean concentric velocity against the set's first eligible
// rep (working, at full weight), clamped 0..100. 20 percent turns the ring red
// and buzzes once; two reps in a row at 20 percent can end the set (opt-in).
constexpr int slowingPercent = 20;     // Velocity loss that turns the ring red.
constexpr int notableDropPercent = 20; // Velocity loss the summary colours.
constexpr int autoEndStreak = 2;       // Consecutive reps at the threshold before auto-end.
constexpr uint16_t topReadyBit = 0x0001;  // Monitor status: REP_TOP_READY.
constexpr int singleMinActivity = 40;     // RC35: smoothed cable speed (mm/s) that counts as working.
constexpr uint32_t shortFlashMs = 2000;
constexpr uint32_t evaluateAfterPeakMs = 350;

// Published to the screen about 10 times a second.
struct View {
    int16_t romPermille = -1;   // Cable position along the learned rep range, 0..1200. -1 hidden.
    int16_t tickPermille = -1;  // Where the trainer counts the top of a rep.
    bool shortRep = false;      // The last rep turned back before the trainer counted it.
    bool slowing = false;       // Rep speed has dropped well below the first working reps.
    bool ramping = false;       // Working reps have not reached the full weight yet.
    int8_t leftBar = -1, rightBar = -1;  // 0..100 live effort per side, -1 hidden.
    uint16_t shortReps = 0;
    int8_t lossPercent = -1;    // RC34: last counted rep's velocity loss, -1 before a baseline.
    uint8_t slowStreak = 0;     // RC34: counted reps in a row at or past slowingPercent.
    uint8_t slowEvents = 0;     // RC34: times the threshold was first reached (buzz once on 0 -> 1).
    uint8_t oneSide = 0;        // RC35: 1 left or 2 right when only that cable is working, 0 otherwise.

    bool operator!=(const View& o) const {
        return romPermille != o.romPermille || tickPermille != o.tickPermille || shortRep != o.shortRep ||
               slowing != o.slowing || ramping != o.ramping || leftBar != o.leftBar ||
               rightBar != o.rightBar || shortReps != o.shortReps || lossPercent != o.lossPercent ||
               slowStreak != o.slowStreak || slowEvents != o.slowEvents || oneSide != o.oneSide;
    }
    bool operator==(const View& o) const { return !(*this != o); }
};

// Kept with the finished set for Set Summary.
struct Summary {
    uint16_t shortReps = 0;
    int16_t avgRangePercent = -1;   // Mean peak of working reps against the learned range.
    int8_t leftPercent = -1;        // Left share of the working load, 0..100.
    int16_t speedDropPercent = -1;  // RC34: velocity loss, first eligible rep vs last counted rep.
    int16_t fullWeightRep = -1;     // Working rep that first reached full weight; 0 = never; -1 n/a.
    // Raw values for the report.
    int16_t bottomMm = -1, topMm = -1, tickMm = -1;
    int16_t trainerTop10 = -1, trainerBottom10 = -1;  // Trainer's range values x10, as sent.
    // RC34: speed and tick details for the report.
    int16_t baselineMcv = -1, lastMcv = -1, baselineRep = -1;  // mm/s, working rep number.
    int16_t maxLossPercent = -1;
    int16_t topReadyMm = -1;        // Median cable height where the trainer flagged top-ready.
    uint16_t topReadySeen = 0;      // Working reps where the flag was seen.
};

class Tracker {
public:
    void reset() { *this = Tracker{}; }

    // Trainer's own range from the rep notification, if it sends one.
    void trainerRange(float top, float bottom) {
        if (top > -3000 && top < 3000) summary_.trainerTop10 = static_cast<int16_t>(top * 10);
        if (bottom > -3000 && bottom < 3000) summary_.trainerBottom10 = static_cast<int16_t>(bottom * 10);
        trainerTop_ = top;
        haveTrainerTop_ = top > 0 && top < 3000;
    }

    // tops: the trainer's free-running top counter. working: credited working reps.
    // status: the monitor frame's status word (REP_TOP_READY etc.), 0 if unknown.
    void observe(int posL, int posR, int velL, int velR, int loadL, int loadR, unsigned sides,
                 bool calibrated, uint32_t tops, uint32_t working, double targetLb, uint32_t now,
                 uint16_t status = 0) {
        if (!sides || sides > 3) { view_.leftBar = view_.rightBar = -1; return; }
        // RC35: automatic single-cable handling. When both handles are off the
        // deck but only one cable is actually working, follow that cable for the
        // range, tick and speed, and hide the balance bars. No separate mode.
        {
            const int aL = velL < 0 ? -velL : velL, aR = velR < 0 ? -velR : velR;
            activityL_ += (aL - activityL_) / 24;
            activityR_ += (aR - activityR_) / 24;
            if (sides == 3) {
                const int strong = activityL_ > activityR_ ? activityL_ : activityR_;
                const int weak = activityL_ > activityR_ ? activityR_ : activityL_;
                if (!oneSide_ && strong >= singleMinActivity && weak * 5 < strong) oneSide_ = activityL_ > activityR_ ? 1 : 2;
                else if (oneSide_ && weak * 2 >= strong) oneSide_ = 0;
                else if (oneSide_ && strong >= singleMinActivity && weak * 5 < strong)
                    oneSide_ = activityL_ > activityR_ ? 1 : 2;
                if (oneSide_) sides = static_cast<unsigned>(oneSide_);
            } else {
                oneSide_ = 0;
            }
            view_.oneSide = static_cast<uint8_t>(oneSide_);
        }
        const bool both = sides == 3;
        const int pos = both ? (posL + posR) / 2 : (sides == 1 ? posL : posR);
        const int vel = both ? (velL + velR) / 2 : (sides == 1 ? velL : velR);
        lastWorking_ = working;
        if (!started_) {
            started_ = true;
            peak_ = trough_ = pos;
            rising_ = true;
            cycleTops_ = tops;
            low_ = high_ = pos;
        }
        if (pos < low_) low_ = pos;
        if (pos > high_) high_ = pos;
        if (calibrated && !calibratedSeen_) {
            calibratedSeen_ = true;
            learnRange();
        }
        // Loading: the lower active side against the per-cable target.
        const double targetCenti = targetLb * 45.359237;
        if (targetLb > 0 && calibrated && summary_.fullWeightRep < 1) {
            // The rep in progress is the next working rep.
            const int lower = both ? (loadL < loadR ? loadL : loadR) : (sides == 1 ? loadL : loadR);
            if (lower >= targetCenti * 0.97) summary_.fullWeightRep = static_cast<int16_t>(working + 1);
        }
        if (targetLb > 0) {
            if (summary_.fullWeightRep < 0) summary_.fullWeightRep = 0;
            view_.ramping = calibrated && summary_.fullWeightRep < 1;
        } else {
            view_.ramping = false;
        }
        // Live bars: each side's force against the target (Echo: against the set peak).
        if (both) {
            int scale = static_cast<int>(targetCenti);
            if (targetLb <= 0) {
                if (loadL > peakSide_) peakSide_ = loadL;
                if (loadR > peakSide_) peakSide_ = loadR;
                scale = peakSide_;
            }
            if (scale > 0) {
                view_.leftBar = static_cast<int8_t>(loadL >= scale ? 100 : 100L * loadL / scale);
                view_.rightBar = static_cast<int8_t>(loadR >= scale ? 100 : 100L * loadR / scale);
            }
        } else {
            view_.leftBar = view_.rightBar = -1;
        }
        // Rep cycles: a rise from a trough to a peak, then back down.
        const int range = haveRange_ ? top_ - bottom_ : (high_ - low_);
        const int hysteresis = range > 0 ? (range * 15 / 100 > 40 ? range * 15 / 100 : 40) : 40;
        if (rising_) {
            if (pos > peak_) { peak_ = pos; peakAt_ = now; }
            if (vel > cycleVel_) cycleVel_ = vel;
            // Mean concentric velocity, as Phoenix: the faster active cable per sample.
            if (vel > 0) {
                const int a = velL < 0 ? -velL : velL, b = velR < 0 ? -velR : velR;
                mcvSum_ += both ? (a > b ? a : b) : (sides == 1 ? a : b);
                ++mcvSamples_;
            }
            // RC34: where the trainer first says this rep reached the top.
            if ((status & topReadyBit) && cycleTopReadyMm_ < 0) cycleTopReadyMm_ = pos;
            if (both && vel > 0) { sumL_ += loadL; sumR_ += loadR; cycleSamples_ = true; }
            if (pos < peak_ - hysteresis) {
                rising_ = false;
                falling_ = pos;
                evaluated_ = false;
            }
        } else {
            if (pos < falling_) falling_ = pos;
            if (!evaluated_ && now - peakAt_ >= evaluateAfterPeakMs) evaluate(tops, calibrated);
            if (pos > falling_ + hysteresis) {
                if (!evaluated_) evaluate(tops, calibrated);
                trough_ = falling_;
                rising_ = true;
                peak_ = pos;
                peakAt_ = now;
                cycleTops_ = tops;
                cycleVel_ = vel > 0 ? vel : 0;
                mcvSum_ = 0; mcvSamples_ = 0;
                cycleTopReadyMm_ = (status & topReadyBit) ? pos : -1;
            }
        }
        if (view_.shortRep && now - shortAt_ >= shortFlashMs) view_.shortRep = false;
        // Arc position.
        const int lo = haveRange_ ? bottom_ : low_;
        const int hi = haveRange_ ? top_ : high_;
        if (hi - lo >= 60) {
            long per = 1000L * (pos - lo) / (hi - lo);
            view_.romPermille = static_cast<int16_t>(per < 0 ? 0 : per > 1200 ? 1200 : per);
            if (haveRange_ && tickMm_ > 0) {
                long t = 1000L * (tickMm_ - lo) / (hi - lo);
                view_.tickPermille = static_cast<int16_t>(t < 0 ? 0 : t > 1200 ? 1200 : t);
            }
        } else {
            view_.romPermille = 0;
        }
    }

    const View& view() const { return view_; }

    Summary summary() const {
        Summary s = summary_;
        s.shortReps = view_.shortReps;
        if (baselineMcv_ > 0) { s.baselineMcv = static_cast<int16_t>(baselineMcv_); s.baselineRep = static_cast<int16_t>(baselineRep_); }
        if (lastMcv_ > 0) s.lastMcv = static_cast<int16_t>(lastMcv_);
        if (readyCount_) {
            int v[3]; const int n = readyCount_ < 3 ? readyCount_ : 3;
            for (int i = 0; i < n; ++i) v[i] = readyMm_[i];
            s.topReadyMm = static_cast<int16_t>(median(v, n));
            s.topReadySeen = static_cast<uint16_t>(readyCount_ > 65535 ? 65535 : readyCount_);
        }
        if (rangeCount_) s.avgRangePercent = static_cast<int16_t>(rangeSum_ / rangeCount_);
        if (loadTotalL_ + loadTotalR_ > 0)
            s.leftPercent = static_cast<int8_t>((100 * loadTotalL_ + (loadTotalL_ + loadTotalR_) / 2) /
                                                (loadTotalL_ + loadTotalR_));
        s.speedDropPercent = static_cast<int16_t>(view_.lossPercent);
        s.maxLossPercent = static_cast<int16_t>(baselineMcv_ > 0 && lastMcv_ > 0 ? maxDrop_ : -1);
        if (haveRange_) { s.bottomMm = static_cast<int16_t>(bottom_); s.topMm = static_cast<int16_t>(top_);
                          s.tickMm = static_cast<int16_t>(tickMm_); }
        return s;
    }

private:
    void learnRange() {
        if (warmupCycles_ == 0) {
            if (high_ - low_ < 60) return;
            bottom_ = low_; top_ = high_;
        } else {
            const int n = warmupCycles_ < 4 ? warmupCycles_ : 4;
            int peaks[4], troughs[4];
            for (int i = 0; i < n; ++i) { peaks[i] = peaks_[i]; troughs[i] = troughs_[i]; }
            top_ = median(peaks, n);
            bottom_ = n ? median(troughs, n) : low_;
            if (bottom_ > low_ + 60 || bottom_ >= top_) bottom_ = low_;
        }
        if (top_ - bottom_ < 60) return;
        haveRange_ = true;
        // Where reps count: the trainer's own top if it is believable, else
        // 85% of the warmup range. Each rep then corrects it (see evaluate).
        tickMm_ = bottom_ + (top_ - bottom_) * 85 / 100;
        if (haveTrainerTop_) {
            for (float scale : {1.0f, 10.0f}) {
                const int candidate = static_cast<int>(trainerTop_ * scale);
                if (candidate > bottom_ + (top_ - bottom_) / 3 && candidate <= top_ + 150) {
                    tickMm_ = candidate;
                    break;
                }
            }
        }
    }

    void evaluate(uint32_t tops, bool calibrated) {
        evaluated_ = true;
        const bool counted = tops != cycleTops_;
        if (!calibrated) {
            peaks_[warmupCycles_ % 4] = peak_;
            troughs_[warmupCycles_ % 4] = trough_;
            ++warmupCycles_;
            return;
        }
        if (!haveRange_) learnRange();
        if (!haveRange_) return;
        const int range = top_ - bottom_;
        const int rise = peak_ - trough_;
        if (rise * 100 < range * 30) return;  // A shuffle, not a rep.
        const int percent = static_cast<int>(100L * (peak_ - bottom_) / range);
        rangeSum_ += percent > 150 ? 150 : percent;
        ++rangeCount_;
        if (counted) {
            // RC34: the trainer's top-ready flag locks the tick: the median of the
            // last three heights where it appeared. Without it, RC33's estimate.
            if (cycleTopReadyMm_ >= 0) {
                readyMm_[readyCount_ % 3] = cycleTopReadyMm_;
                ++readyCount_;
                int v[3]; const int n = readyCount_ < 3 ? readyCount_ : 3;
                for (int i = 0; i < n; ++i) v[i] = readyMm_[i];
                tickMm_ = median(v, n);
            } else if (!readyCount_ && peak_ < tickMm_) {
                tickMm_ = peak_;  // The trainer counted lower than we thought.
            }
            if (cycleSamples_) { loadTotalL_ += sumL_ / 64; loadTotalR_ += sumR_ / 64; }
            const int mcv = mcvSamples_ ? static_cast<int>(mcvSum_ / mcvSamples_) : 0;
            // Ramp reps (below full weight) never become the baseline, as in Phoenix.
            const uint32_t repNumber = lastWorking_ ? lastWorking_ : 1;
            const bool eligible = summary_.fullWeightRep != 0 &&
                (summary_.fullWeightRep < 0 || repNumber >= static_cast<uint32_t>(summary_.fullWeightRep));
            if (mcv > 0 && eligible) {
                lastMcv_ = mcv;
                if (baselineMcv_ <= 0) {
                    baselineMcv_ = mcv;
                    baselineRep_ = static_cast<int>(repNumber);
                } else {
                    int loss = 100 - 100 * mcv / baselineMcv_;
                    loss = loss < 0 ? 0 : loss > 100 ? 100 : loss;
                    view_.lossPercent = static_cast<int8_t>(loss);
                    if (loss > maxDrop_) maxDrop_ = loss;
                    const bool slow = loss >= slowingPercent;
                    if (slow && !view_.slowing && view_.slowEvents < 255) ++view_.slowEvents;
                    view_.slowing = slow;
                    view_.slowStreak = slow ? static_cast<uint8_t>(view_.slowStreak < 255 ? view_.slowStreak + 1 : 255) : 0;
                }
            }
        } else {
            if (!readyCount_ && peak_ >= tickMm_) tickMm_ = peak_ + 10;  // It went this high and still didn't count.
            if (view_.shortReps < UINT16_MAX) ++view_.shortReps;
            view_.shortRep = true;
            shortAt_ = peakAt_;
        }
        sumL_ = sumR_ = 0;
        cycleSamples_ = false;
    }

    static int median(int* v, int n) {
        for (int i = 1; i < n; ++i)
            for (int j = i; j > 0 && v[j - 1] > v[j]; --j) { const int t = v[j]; v[j] = v[j - 1]; v[j - 1] = t; }
        return n ? v[n / 2] : 0;
    }

    View view_;
    Summary summary_;
    bool started_ = false, calibratedSeen_ = false, haveRange_ = false, haveTrainerTop_ = false;
    float trainerTop_ = 0;
    bool rising_ = true, evaluated_ = true, cycleSamples_ = false;
    int peak_ = 0, trough_ = 0, falling_ = 0, low_ = 0, high_ = 0;
    int bottom_ = 0, top_ = 0, tickMm_ = 0;
    uint32_t peakAt_ = 0, shortAt_ = 0, cycleTops_ = 0, lastWorking_ = 0;
    int cycleVel_ = 0, peakSide_ = 0;
    long sumL_ = 0, sumR_ = 0, loadTotalL_ = 0, loadTotalR_ = 0;
    int peaks_[4] = {}, troughs_[4] = {}, warmupCycles_ = 0;
    long rangeSum_ = 0; int rangeCount_ = 0;
    int maxDrop_ = 0;
    int activityL_ = 0, activityR_ = 0, oneSide_ = 0;
    long mcvSum_ = 0; int mcvSamples_ = 0;
    int baselineMcv_ = 0, baselineRep_ = 0, lastMcv_ = 0;
    int cycleTopReadyMm_ = -1, readyMm_[3] = {}; uint32_t readyCount_ = 0;
};

}  // namespace ready_insight
