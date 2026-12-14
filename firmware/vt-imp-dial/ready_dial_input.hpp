#pragma once

#include <cstdint>
#include "ready_weight.hpp"

namespace ready_dial_input {

class Response {
public:
    double nextWeight(double currentLb, int direction, uint32_t detentUs, bool quick, bool metric = false) {
        if (direction != weightDirection_ || detentUs - lastWeightUs_ >= fastGapUs)
            weightRun_ = 1;
        else if (weightRun_ < coarseRun)
            ++weightRun_;
        weightDirection_ = direction;
        lastWeightUs_ = detentUs;
        const int fine = quick ? 5 : 1;
        const int coarse = quick ? 10 : 5;
        const int interval = weightRun_ >= coarseRun ? coarse : fine;
        // One grid unit is one pound or half a kilogram. Conversion occurs
        // only for this click; changing the display unit keeps the saved target.
        const double gridPerLb = metric ? 2.0 * ready_weight::kgPerLb : 1.0;
        const double mark = currentLb * gridPerLb / interval;
        const double next = direction > 0 ? std::floor(mark + 1e-9) + 1 : std::ceil(mark - 1e-9) - 1;
        const double pounds = next * interval / gridPerLb;
        if (pounds < ready_weight::minLb) return ready_weight::minLb;
        if (pounds > ready_weight::maxLb) return ready_weight::maxLb;
        return pounds;
    }

    bool acceptSelection(int direction, uint32_t detentUs, uint32_t displayMs) {
        // Pace both the physical clicks and the visible changes. A batch of
        // old encoder events after a screen draw must not jump several rows.
        const uint32_t displayGapMs = displayMs - lastDisplayMs_;
        if (direction == selectionDirection_ && displayGapMs < 1000u &&
            (detentUs - lastSelectionUs_ < selectionGapMs * 1000u || displayGapMs < selectionGapMs))
            return false;
        selectionDirection_ = direction;
        lastSelectionUs_ = detentUs;
        lastDisplayMs_ = displayMs;
        return true;
    }

    void clearWeightRun() { weightDirection_ = 0; }

private:
    static constexpr uint32_t fastGapUs = 95000;
    static constexpr unsigned coarseRun = 4;
    static constexpr uint32_t selectionGapMs = 150;
    int weightDirection_ = 0;
    unsigned weightRun_ = 0;
    uint32_t lastWeightUs_ = 0;
    int selectionDirection_ = 0;
    uint32_t lastSelectionUs_ = 0;
    uint32_t lastDisplayMs_ = 0;
};

} // namespace ready_dial_input
