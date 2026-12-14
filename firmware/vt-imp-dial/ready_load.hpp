#pragma once

#include <cstddef>
#include <cstdint>

namespace ready_load {

enum class Result { Unknown, Below, Reached };

struct View {
    int currentTenthsLb = -1;
    int peakTenthsLb = -1;
    bool targetReached = false;
    Result lastRep = Result::Unknown;
    int targetPercent = -1; // Current sample, using the lower of two participating loads.
    int peakPercent = -1;   // Echo: current per-cable mean as a percentage of its peak this set.
    int currentTenthsKg = -1;
    int peakTenthsKg = -1;

    int currentTenths(bool metric) const {
        return metric && currentTenthsLb >= 0 ? currentTenthsKg : currentTenthsLb;
    }

    void clearCurrent() {
        currentTenthsLb = currentTenthsKg = -1;
        targetPercent = peakPercent = -1;
    }

    bool operator!=(const View& other) const {
        return currentTenthsKg != other.currentTenthsKg || peakTenthsKg != other.peakTenthsKg ||
               currentTenthsLb != other.currentTenthsLb || peakTenthsLb != other.peakTenthsLb ||
               targetReached != other.targetReached || lastRep != other.lastRep ||
               targetPercent != other.targetPercent || peakPercent != other.peakPercent;
    }
};

// The BLE worker supplies fresh, sequential monitor samples. activeSides bits
// 0/1 identify the left/right cables extended from their own dock positions.
class Tracker {
public:
    const View& view() const { return view_; }

    void unavailable() { view_.clearCurrent(); }

    void gap() {
        unavailable();
        incompleteRep_ = true;
    }

    void observe(const uint8_t* frame, std::size_t size, unsigned activeSides, bool working, double targetLb) {
        if (!working || !activeSides) {
            unavailable();
            return;
        }
        if (activeSides > 3) {
            gap();
            return;
        }

        // Once a second cable joins, an earlier one-sided hit does not qualify
        // this rep. A side returning to the deck cannot shrink the requirement.
        if ((repSides_ | activeSides) != repSides_) {
            repSides_ |= activeSides;
            haveTargetSample_ = false;
            view_.targetReached = false;
        }

        if (!frame || size != 26) {
            gap();
            return;
        }
        // Phoenix ProtocolParser.parseMonitorPacket at 86dff642: A and B
        // loads are unsigned little-endian hundredths of a kilogram.
        const int left = frame[8] + 256 * frame[9];
        const int right = frame[14] + 256 * frame[15];
        constexpr int maxCentiKg = 10000; // Trainer+ is rated to 100 kg per cable.
        if (((activeSides & 1) && left > maxCentiKg) || ((activeSides & 2) && right > maxCentiKg)) {
            gap();
            return;
        }

        constexpr double centiKgPerLb = 45.359237;
        const int twiceMean = activeSides == 3 ? left + right : 2 * (activeSides == 1 ? left : right);
        const double meanCentiKg = twiceMean * 0.5;
        view_.currentTenthsKg = static_cast<int>(meanCentiKg / 10 + 0.5);
        if (view_.currentTenthsKg > view_.peakTenthsKg) view_.peakTenthsKg = view_.currentTenthsKg;
        view_.currentTenthsLb = static_cast<int>(meanCentiKg * 10 / centiKgPerLb + 0.5);
        if (view_.currentTenthsLb > view_.peakTenthsLb) view_.peakTenthsLb = view_.currentTenthsLb;

        view_.targetPercent = -1;
        if (targetLb == 0) {
            // Echo has no selected weight. Its peak and fill use the same
            // unrounded working samples as the numeric per-cable readouts.
            if (twiceMean > echoPeakTwiceCentiKg_) echoPeakTwiceCentiKg_ = twiceMean;
            view_.peakPercent = echoPeakTwiceCentiKg_ ? 100 * twiceMean / echoPeakTwiceCentiKg_ : 0;
        } else if (targetLb > 0 && activeSides == repSides_) {
            haveTargetSample_ = true;
            const double threshold = targetLb * centiKgPerLb - 1e-8;
            const int lower = activeSides == 3 ? (left < right ? left : right) :
                              (activeSides == 1 ? left : right);
            const bool atTarget = lower >= threshold;
            view_.targetPercent = atTarget ? 100 : static_cast<int>(100.0 * lower / threshold);
            if (atTarget) view_.targetReached = true;
        }
    }

    void finishRep(unsigned delta) {
        if (!delta) return;
        // Several reps in one notification cannot be matched to individual
        // force samples. Preserve the set peak and start a fresh rep window.
        view_.lastRep = Result::Unknown;
        if (delta == 1 && haveTargetSample_) {
            if (view_.targetReached) view_.lastRep = Result::Reached;
            else if (!incompleteRep_) view_.lastRep = Result::Below;
        }
        view_.targetReached = false;
        view_.targetPercent = -1;
        haveTargetSample_ = false;
        incompleteRep_ = false;
        repSides_ = 0;
    }

private:
    View view_;
    int echoPeakTwiceCentiKg_ = 0;
    unsigned repSides_ = 0;
    bool haveTargetSample_ = false;
    bool incompleteRep_ = false;
};

}  // namespace ready_load
