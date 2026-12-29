#pragma once

#include <Arduino.h>
#include <Wire.h>
#include "ready_rotation.hpp"

namespace touch_retry {

enum class Kind : uint8_t { None, Tap, Left, Right, Up, Down, Hold };
struct Event {
    Kind kind;
    int x;
    int y;
};
struct PageSwipes {
    bool up = false, down = false;
};

namespace detail {
constexpr uint8_t kAddress = 0x15;
constexpr uint8_t kIrq = 9;
constexpr uint8_t kReset = 10;
static volatile uint32_t reports = 0;
static uint32_t consumed = 0;
static bool busReady = false;
static int rotation = 0;  // Steps of 15 degrees clockwise, matching the panel.

static void IRAM_ATTR reportReady() {
    reports = reports + 1;
}

// The controller reports native panel directions; turn them with the picture.
inline Kind swipe(int nativeDirection) {
    constexpr Kind clockwise[] = {Kind::Up, Kind::Right, Kind::Down, Kind::Left};
    const int direction = ready_rotation::turnDirection(rotation, nativeDirection);
    return direction < 0 ? Kind::None : clockwise[direction];
}

inline Kind hardwareGesture(int gesture) {
    switch (gesture) {
        case 0x01: return swipe(0);
        case 0x02: return swipe(2);
        case 0x03: return swipe(3);
        case 0x04: return swipe(1);
        case 0x05: return Kind::Tap;
        default: return Kind::None;
    }
}

struct Contact {
    bool tracking = false;
    bool valid = false;
    bool moved = false;
    bool swipeSent = false;
    uint32_t downAt = 0;
    int downX = 0, downY = 0, lastX = 0, lastY = 0;
    Kind reportedSwipe = Kind::None;

    void start(uint32_t now, int x, int y) {
        tracking = valid = true;
        moved = false;
        swipeSent = false;
        reportedSwipe = Kind::None;
        downAt = now;
        downX = lastX = x;
        downY = lastY = y;
    }

    void position(int x, int y) {
        lastX = x;
        lastY = y;
        if (abs(x - downX) > 18 || abs(y - downY) > 18) moved = true;
    }

    Kind stroke() const {
        const int dx = lastX - downX, dy = lastY - downY;
        const int ax = abs(dx), ay = abs(dy);
        // Require an intentional stroke along one axis on the 360 px display.
        if (ax >= 45 && ax * 2 >= ay * 3) return dx < 0 ? Kind::Left : Kind::Right;
        if (ay >= 45 && ay * 2 >= ax * 3) return dy < 0 ? Kind::Up : Kind::Down;
        return Kind::None;
    }
    Kind finish(uint32_t now, bool allowHold=false) const {
        if (!valid || swipeSent) return Kind::None;
        if (allowHold && !moved && reportedSwipe==Kind::None && now-downAt>=800) return Kind::Hold;
        if (now-downAt>1400) return Kind::None;
        const Kind direction = stroke();
        if (direction != Kind::None) return direction;
        if (reportedSwipe != Kind::None) return reportedSwipe;
        return !moved && now - downAt <= 800 ? Kind::Tap : Kind::None;
    }
};
static Contact contact;
}  // namespace detail

// A finger already down belongs to the old picture, so its release does nothing.
inline void setRotation(int step) {
    if (step == detail::rotation) return;
    detail::rotation = step;
    detail::contact.valid = false;
}

inline bool begin() {
    using namespace detail;
    busReady = Wire.begin(11, 12, 400000);
    if (!busReady) return false;
    Wire.setTimeOut(10);
    pinMode(kIrq, INPUT_PULLUP);
    pinMode(kReset, OUTPUT);
    digitalWrite(kReset, LOW);
    delay(200);
    digitalWrite(kReset, HIGH);
    delay(200);
    attachInterrupt(kIrq, reportReady, FALLING);
    return true;
}

inline bool nextEvent(Event& event, bool allowHold=false, PageSwipes early={}) {
    using namespace detail;
    static uint32_t lastRead = 0, failureAt = 0, releasedAt = 0;
    static bool failed = false, sawRelease = false;
    const uint32_t now = millis();
    const uint32_t sequence = reports;
    const bool fresh = sequence != consumed;
    // Some configurations interrupt on contact or gestures only. Poll until
    // release so a slow stroke and a release without an IRQ both work.
    const uint32_t pollMs = early.up || early.down ? 8 : 25;
    if (!busReady || (!fresh && (!contact.tracking || now - lastRead < pollMs))) return false;
    if (failed && now - failureAt < 500) return false;
    consumed = sequence;
    lastRead = now;
    Wire.beginTransmission(kAddress);
    Wire.write(0x01);
    if (Wire.endTransmission(false) != 0 || Wire.requestFrom(kAddress, size_t{6}) != 6) {
        // Never turn an incomplete gesture into a button tap after recovery.
        contact.valid = false;
        failed = true;
        failureAt = now;
        return false;
    }
    failed = false;
    const int gesture = Wire.read();
    const int fingers = Wire.read() & 0x0f;
    const int xHigh = Wire.read();
    const int nativeX = ((xHigh & 0x0f) << 8) | Wire.read();
    const int yHigh = Wire.read();
    const int nativeY = ((yHigh & 0x0f) << 8) | Wire.read();
    const bool inPanel = nativeX < 360 && nativeY < 360;
    const auto [x, y] = ready_rotation::toPicture(rotation, nativeX, nativeY);
    const Kind reported = hardwareGesture(gesture);
    // At 45 degrees a reported swipe has no direction here; the stroke decides.
    const bool vagueSwipe = gesture >= 0x01 && gesture <= 0x04 && reported == Kind::None;
    const bool down = fingers > 0 && (xHigh >> 6) != 1;
    if (down && !contact.tracking) contact.start(now, x, y);

    if (contact.tracking) {
        if (fingers > 1 || (gesture && reported == Kind::None && !vagueSwipe && !(allowHold && gesture==0x0c))) contact.valid = false;
        if (reported != Kind::None && reported != Kind::Tap) contact.reportedSwipe = reported;
        if (vagueSwipe) contact.moved = true;
        if (down && !inPanel) contact.valid = false;
        // A release may clear the coordinate registers to zero or 0xfff.
        if (inPanel && (down || nativeX || nativeY)) contact.position(x, y);
        if (down) {
            if (!contact.valid || contact.swipeSent || now - contact.downAt > 1400) return false;
            const Kind direction = contact.stroke();
            if (!(direction == Kind::Up && early.up) && !(direction == Kind::Down && early.down))
                return false;
            contact.swipeSent = true;
            event = {direction, contact.downX, contact.downY};
            return true;
        }

        const Kind result = contact.finish(now,allowHold);
        contact.tracking = false;
        sawRelease = true;
        releasedAt = now;
        if (result == Kind::None) return false;
        event = {result, contact.downX, contact.downY};
        return true;
    }
    // A quick gesture may arrive as just a gesture IRQ after finger-up.
    // Suppress repeated reports following a release, but allow a genuine
    // next contact to start immediately.
    if (!fresh || !inPanel || fingers > 1 || reported == Kind::None ||
        (sawRelease && now - releasedAt < 200)) return false;
    sawRelease = true;
    releasedAt = now;
    event = {reported, x, y};
    return true;
}

inline bool contactActive() {
    return detail::contact.tracking && detail::contact.valid;
}

// A read error invalidates the gesture but does not establish finger-up.
inline bool contactHeld() { return detail::contact.tracking; }

inline bool tapOrigin(int& x, int& y) {
    const auto& c = detail::contact;
    if (!contactActive() || c.moved || c.swipeSent || c.reportedSwipe != Kind::None) return false;
    x = c.downX;
    y = c.downY;
    return true;
}

inline bool nextTap(int& x, int& y) {
    Event e{};
    if (!nextEvent(e) || e.kind != Kind::Tap) return false;
    x = e.x;
    y = e.y;
    return true;
}
}  // namespace touch_retry
