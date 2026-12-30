#pragma once

#include <cstdint>
#include <cstdio>

// Screen rotation in clockwise steps of 15 degrees (0-23). Each angle splits
// into the nearest quarter turn, which the LCD controller does for free, and a
// tilt of at most 45 degrees either way, which ready_tilt.hpp draws. The touch
// controller always reports native panel coordinates; these helpers turn them
// to match the picture.
namespace ready_rotation {

constexpr int side = 360;
constexpr int steps = 24, stepDegrees = 15, stepsPerQuarter = 6;

struct Point { int x, y; };

inline int valid(int step) { return step >= 0 && step < steps ? step : 0; }
inline int wrap(int step) { return ((step % steps) + steps) % steps; }
// Not "degrees": Arduino.h defines that as a macro.
inline int angle(int step) { return valid(step) * stepDegrees; }

inline int quarter(int step) { return (valid(step) + stepsPerQuarter / 2) / stepsPerQuarter & 3; }
// Steps left after the quarter turn, -3 to 2.
inline int tilt(int step) {
    return (valid(step) + stepsPerQuarter / 2) % stepsPerQuarter - stepsPerQuarter / 2;
}

struct Turn { int32_t cos, sin; };  // 16.16 fixed point
inline Turn turn(int tiltSteps) {
    static constexpr int32_t cosines[] = {65536, 63303, 56756, 46341};
    static constexpr int32_t sines[] = {0, 16962, 32768, 46341};
    const int n = tiltSteps < 0 ? -tiltSteps : tiltSteps;
    if (n > 3) return {65536, 0};
    return {cosines[n], tiltSteps < 0 ? -sines[n] : sines[n]};
}

// Native panel position to the position in the picture the user sees.
inline Point quarterToPicture(int turns, int x, int y) {
    switch (turns) {
        case 1: return {y, side - 1 - x};
        case 2: return {side - 1 - x, side - 1 - y};
        case 3: return {side - 1 - y, x};
        default: return {x, y};
    }
}
inline Point toPicture(int step, int x, int y) {
    const Point p = quarterToPicture(quarter(step), x, y);
    const int t = tilt(step);
    if (!t) return p;
    // Half pixels: the picture turns about the middle of the glass, 179.5.
    const Turn r = turn(t);
    const int dx = 2 * p.x - (side - 1), dy = 2 * p.y - (side - 1);
    const auto place = [](int64_t v) {
        const int n = int((v + (int64_t(side - 1) << 16) + 65536) >> 17);
        return n < 0 ? 0 : (n >= side ? side - 1 : n);
    };
    return {place(int64_t(dx) * r.cos + int64_t(dy) * r.sin), place(int64_t(dy) * r.cos - int64_t(dx) * r.sin)};
}

// Directions are numbered clockwise: 0 up, 1 right, 2 down, 3 left. At 45
// degrees the controller's four directions fall between ours, so -1: unknown.
inline int turnDirection(int step, int direction) {
    const int t = tilt(step);
    return t == 3 || t == -3 ? -1 : (direction - quarter(step)) & 3;
}

}  // namespace ready_rotation
