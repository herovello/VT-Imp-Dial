#pragma once

#include <Arduino.h>
#include <algorithm>
#include "ready_battery_state.hpp"

namespace ready_battery {

constexpr int unknown = -1;
constexpr int external = -2;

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

// V1.1: a full cell reads differently on each dial (cell, charger cutoff,
// divider and ADC tolerance), so the reading that counts as 100% is learned.
// The rail cannot report "charge finished", so a long unbroken spell on USB
// stands in for it. Empty stays put; the scale above it stretches to fit.
constexpr unsigned nominalFullMv = 4200;
constexpr unsigned lowestFullMv = 4000;             // Lower than this is a weak or part-charged cell.
constexpr uint32_t fullChargeMs = 8u * 3600u * 1000u;
constexpr uint32_t settleMs = 60000;                // Let the cell settle after unplugging.

inline bool validFull(int mv) { return mv >= int(lowestFullMv) && mv <= int(nominalFullMv); }

inline int calibratedPercent(unsigned mv, unsigned fullMv) {
    const int percent = estimatePercent(mv), full = estimatePercent(fullMv);
    if (percent < 0 || full <= 0) return percent;
    return std::min(100, (percent * 100 + full / 2) / full);
}

class Reader {
public:
    void restoreFull(int mv) { if (validFull(mv)) fullMv_ = mv; }
    unsigned fullMilliVolts() const { return fullMv_; }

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
        if (state == external) {
            if (!onUsb_) { onUsb_ = true; usbSinceMs_ = now; longCharge_ = false; }
            if (now - usbSinceMs_ >= fullChargeMs) longCharge_ = true;
            settling_ = false;
            if (longCharge_ && lastCell_ >= 0) lastCell_ = 100;
        }
        if (state < 0) {
            reading_ = state;
            filteredMv_ = 0;
        } else {
            filteredMv_ = filteredMv_ ? (3 * filteredMv_ + railMv_ + 2) / 4 : railMv_;
            if (onUsb_) {  // Just unplugged.
                onUsb_ = false;
                settling_ = longCharge_;
                longCharge_ = false;
                unpluggedMs_ = now;
            }
            if (settling_ && now - unpluggedMs_ >= settleMs) {
                settling_ = false;
                const int full = std::min(filteredMv_, nominalFullMv);
                if (validFull(full)) fullMv_ = full;
            }
            reading_ = settling_ && validFull(std::min(filteredMv_, nominalFullMv))
                           ? 100 : calibratedPercent(filteredMv_, fullMv_);
            if (reading_ >= 0) lastCell_ = reading_;
        }
        return reading_;
    }

    // V1: what the face shows. On USB, 2 s of USB, then 2 s of bolt + last reading.
    int shown(uint32_t now) const {
        if (reading_ != external || !((now / alternateMs) & 1)) return reading_;
        return lastCell_ >= 0 ? charging + lastCell_ : chargingUnknown;
    }

    unsigned railMilliVolts() const { return railMv_; }

private:
    bool sampled_ = false;
    uint32_t lastPollMs_ = 0;
    unsigned railMv_ = 0;
    unsigned filteredMv_ = 0;
    int reading_ = unknown;
    int lastCell_ = unknown;
    unsigned fullMv_ = nominalFullMv;
    bool onUsb_ = false;
    bool longCharge_ = false;
    bool settling_ = false;
    uint32_t usbSinceMs_ = 0;
    uint32_t unpluggedMs_ = 0;
};

}  // namespace ready_battery
