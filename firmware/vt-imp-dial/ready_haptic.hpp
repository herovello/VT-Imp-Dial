#pragma once

#include <Wire.h>
#include <cstddef>
#include <cstdint>

namespace ready_haptic {

// The Waveshare knob's DRV2605 shares SDA11/SCL12 with the touchscreen.
// The device's effect sequencer times the pulse, independent of the UI loop.
constexpr uint8_t address = 0x5a;
constexpr uint8_t strongClick = 1;  // One firm tap, over well before a fast rep ends.
constexpr uint8_t strongBuzz = 14;
constexpr uint8_t alert750ms = 15;

enum class Result { Unavailable, Ready, Off, Sent, DriverError, DriverFault, UnknownChip, DidNotStart };
static Result result = Result::Unavailable;
static bool configured = false;
static bool buzzing = false;  // A longer effect was started and may still be running.

inline Result lastResult() { return result; }

inline const char* message(Result value) {
    switch (value) {
    case Result::Ready:       return "Driver ready";
    case Result::Off:         return "Vibration off";
    case Result::Sent:        return "Pulse sent";
    case Result::Unavailable: return "Driver not found";
    case Result::DriverError: return "Driver I/O error";
    case Result::DriverFault: return "Driver fault";
    case Result::UnknownChip: return "Unknown driver";
    case Result::DidNotStart: return "Pulse did not start";
    }
    return "Driver I/O error";
}

inline bool writeRegister(uint8_t reg, uint8_t value) {
    Wire.beginTransmission(address);
    Wire.write(reg);
    Wire.write(value);
    return Wire.endTransmission(true) == 0;
}

inline int readRegister(uint8_t reg) {
    Wire.beginTransmission(address);
    Wire.write(reg);
    if (Wire.endTransmission(false) != 0 || Wire.requestFrom(address, std::size_t{1}) != 1)
        return -1;
    return Wire.read();
}

inline bool begin() {
    configured = false;
    const int status = readRegister(0x00);
    if (status < 0) { result = Result::Unavailable; return false; }
    // 3 = DRV2605, 7 = DRV2605L. Both have TI's licensed ROM library.
    if ((status >> 5) != 3 && (status >> 5) != 7) {
        result = Result::UnknownChip;
        return false;
    }
    if (status & 0x03) { result = Result::DriverFault; return false; }
    result = Result::DriverError;
    if (!writeRegister(0x0c, 0) || !writeRegister(0x01, 0)) return false;
    const int feedback = readRegister(0x1a);
    if (feedback < 0 || !writeRegister(0x1a, uint8_t(feedback | 0x80)) ||
        !writeRegister(0x03, 6) || !writeRegister(0x05, 0))
        return false;
    // Retain the board's motor voltage limits, feedback calibration and drive
    // timing. Selection 6 is the LRA effect library; slot 2 ends every effect.
    configured = true;
    result = Result::Ready;
    return true;
}

inline Result play(uint8_t effect, bool verifyStart) {
    if (!writeRegister(0x0c, 0) || !writeRegister(0x04, effect) || !writeRegister(0x0c, 1)) {
        configured = false;
        return result = Result::DriverError;
    }
    if (verifyStart) {
        const int running = readRegister(0x0c);
        if (running < 0) { configured = false; return result = Result::DriverError; }
        if (!(running & 1)) { configured = false; return result = Result::DidNotStart; }
    }
    buzzing = effect != strongClick;
    return result = Result::Sent;
}

inline Result pulse(bool enabled, uint8_t effect = strongBuzz) {
    if (!enabled) return Result::Off;
    // A missed boot probe or an I/O failure can clear configured. Recheck the
    // device on the next cue so it can recover without replaying a missed rep.
    if (!configured && !begin()) return result;
    return play(effect, effect == alert750ms);
}

// A user-initiated preview rechecks the chip and its overcurrent/temperature
// flags. GO readback confirms the driver started, not that the motor moved.
inline Result preview(bool enabled, uint8_t effect = alert750ms) {
    if (!enabled) return result = Result::Off;
    if (!begin()) return result;
    return play(effect, true);
}

// V1.1: the tap on each rep. Starting an effect stops the one before it, so a
// tap waits for a running reminder or warning to finish, and is dropped when it
// would come too late to belong to its rep.
constexpr uint32_t tapWaitMs = 400, tapPollMs = 15;
static bool tapWaiting = false;
static uint32_t tapAskedAt = 0, tapCheckedAt = 0;

inline void cancelTap() { tapWaiting = false; }
inline void requestTap(uint32_t now) {
    tapWaiting = true;
    tapAskedAt = now;
    tapCheckedAt = now - tapPollMs;
}
// Call on every pass, after any longer buzz has been started. True when this
// call tried to play the tap; lastResult() says how that went.
inline bool serviceTap(uint32_t now) {
    if (!tapWaiting) return false;
    if (now - tapAskedAt > tapWaitMs) { tapWaiting = false; return false; }
    if (buzzing) {
        if (now - tapCheckedAt < tapPollMs) return false;
        tapCheckedAt = now;
        const int running = readRegister(0x0c);  // The chip clears GO when an effect ends.
        if (running >= 0 && (running & 1)) return false;
        buzzing = false;
    }
    tapWaiting = false;
    pulse(true, strongClick);
    return true;
}

} // namespace ready_haptic
