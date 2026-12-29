#pragma once

#include <Arduino.h>
#include <algorithm>
#include "ready_battery_state.hpp"

namespace ready_battery {

// ESP32-S3-Knob-Touch-LCD-1.8 schematic, sheets 2 and 4: BATT_ADC on GPIO1,
// two equal 10k resistors on the switched supply. USB can raise this rail
// above the cell voltage. No battery presence or charge-current reading.
constexpr uint8_t sensePin = 1;

inline int estimatePercent(unsigned railMv) {
    if (railMv >= 4350 && railMv <= 5500) return external;
    if (railMv < 2800 || railMv > 4230) return unknown;

    // Indicative single-cell discharge curve under light load. Linear
    // interpolation between voltage landmarks is only a charge estimate.
    struct Point { unsigned mv; int percent; };
    constexpr Point curve[] = {
        {3300, 0}, {3500, 8}, {3600, 20}, {3700, 35}, {3800, 50},
        {3900, 65}, {4000, 78}, {4100, 90}, {4200, 100}
    };
    if (railMv <= curve[0].mv) return 0;
    for (size_t i = 1; i < sizeof(curve) / sizeof(curve[0]); ++i) {
        const Point lo = curve[i - 1], hi = curve[i];
        if (railMv <= hi.mv) {
            const unsigned width = hi.mv - lo.mv;
            return lo.percent + ((railMv - lo.mv) * (hi.percent - lo.percent) + width / 2) / width;
        }
    }
    return 100;
}

// The estimate only has to be right to the nearest quarter or so.
constexpr int stageFloor[] = {10, 30, 55, 80};  // Lowest percent for 1, 2, 3 and 4 bars.
constexpr int stageMargin = 3;  // A stage comes back only this far above its floor, so it cannot flicker.

inline int stageFor(int percent, int current) {
    int stage = 0;
    for (int i = 0; i < fullLevel; ++i)
        if (percent >= stageFloor[i] + (isLevel(current) && i >= current ? stageMargin : 0)) stage = i + 1;
    return stage;
}

class Reader {
public:
    int poll(uint32_t now) {
        if (sampled_ && now - lastPollMs_ < 1000) return reading_;
        sampled_ = true;
        lastPollMs_ = now;

        // Use the Arduino core's calibrated millivolt API (default high
        // attenuation). Take the median to reject isolated ADC glitches.
        uint32_t samples[5];
        for (auto& mv : samples) mv = analogReadMilliVolts(sensePin);
        std::sort(samples, samples + 5);
        railMv_ = 2u * samples[2];
        // The sketch profile routes Serial to native USB CDC. An open port
        // proves host power; a closed port or charger is handled by voltage.
        const int state = Serial ? external : estimatePercent(railMv_);
        if (state < 0) {
            reading_ = state;
            filteredMv_ = 0;
        } else {
            filteredMv_ = filteredMv_ ? (3 * filteredMv_ + railMv_ + 2) / 4 : railMv_;
            reading_ = stageFor(estimatePercent(filteredMv_), reading_);
        }
        return reading_;
    }

    unsigned railMilliVolts() const { return railMv_; }

private:
    bool sampled_ = false;
    uint32_t lastPollMs_ = 0;
    unsigned railMv_ = 0;
    unsigned filteredMv_ = 0;
    int reading_ = unknown;
};

}  // namespace ready_battery
