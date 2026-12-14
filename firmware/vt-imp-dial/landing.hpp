#pragma once

// RC37: power-on landing animation (Settings → Landing screen).
// 2 seconds, 80 frames of 25 ms, matching imp-dial-startup-2s.gif:
//   frames 0-9    fade in from black
//   frames 13-15  and 21-23 lightning flashes
//   frames 30-46  shine sweeps across the IMP DIAL title
//   frames 53-63  wink
//   every frame   the floor grid scrolls (1.5 s loop)
// The base frame is stored once; each frame repaints only the regions whose
// effect changed. Frames are chosen by elapsed time, so a slow transfer skips
// frames instead of stretching the animation.

#include "landing_assets.hpp"
#include <algorithm>
#include <cstdint>

namespace landing {

constexpr int frameMs = 25;
constexpr int frameCount = 80;
constexpr uint32_t animationMs = frameMs * frameCount;  // 2.0 s
constexpr uint32_t holdUntilMs = 3000;  // Keep the last frame until Bluetooth connects, at most 3 s in all.

// Effect strengths per frame, 0-256, measured from the preview GIF.
inline int fade(int f) {
    static constexpr uint16_t ramp[10] = {0, 6, 25, 54, 89, 130, 164, 200, 231, 248};
    return f < 10 ? ramp[f < 0 ? 0 : f] : 256;
}
inline int lightning(int f) {
    switch (f) {
        case 13: case 15: case 21: case 23: return 48;
        case 14: case 22: return 245;
        default: return 0;
    }
}
inline int wink(int f) {
    if (f == 53) return 125;
    if (f == 63) return 108;
    return f >= 54 && f <= 62 ? 256 : 0;
}
constexpr int noShine = -10000;
inline int shineDx(int f) {
    using namespace landing_art;
    return f >= shineFirstFrame && f <= shineLastFrame ? shineStartDx + shineStep * (f - shineFirstFrame) : noShine;
}
inline int gridPhase(int f) {
    using namespace landing_art;
    return ((f - gridFirstFrame) % gridPhases + gridPhases) % gridPhases;
}

struct State {
    int fade = -1, lightning = -1, wink = -1, shineDx = noShine - 1, grid = -1;
    static State at(int f) { return {landing::fade(f), landing::lightning(f), landing::wink(f), landing::shineDx(f), gridPhase(f)}; }
};

inline uint16_t mix565(uint16_t a, uint16_t b, int t) {  // t: 0 = a, 256 = b
    const int ar = a >> 11, ag = (a >> 5) & 63, ab = a & 31;
    const int br = b >> 11, bg = (b >> 5) & 63, bb = b & 31;
    return uint16_t(((ar + (((br - ar) * t) >> 8)) << 11) | ((ag + (((bg - ag) * t) >> 8)) << 5) |
                    (ab + (((bb - ab) * t) >> 8)));
}

// Compose one row segment [x, x+w) of the frame described by s.
inline void composeRow(uint16_t* out, int x, int w, int y, const State& s) {
    using namespace landing_art;
    std::copy_n(base + y * side + x, w, out);
    const int end = x + w;
    if (s.lightning > 0 && y >= lightningY && y < lightningY + lightningH) {
        const uint16_t* src = landing_art::lightning + (y - lightningY) * lightningW - lightningX;
        for (int c = std::max(x, lightningX); c < std::min(end, lightningX + lightningW); ++c)
            out[c - x] = mix565(out[c - x], src[c], s.lightning);
    }
    if (s.wink > 0 && y >= winkY && y < winkY + winkH) {
        const uint16_t* src = landing_art::wink + (y - winkY) * winkW - winkX;
        for (int c = std::max(x, winkX); c < std::min(end, winkX + winkW); ++c)
            out[c - x] = mix565(out[c - x], src[c], s.wink);
    }
    if (y >= gridY && y < gridY + gridH) {
        const int8_t* d = gridDelta + (s.grid * gridH + (y - gridY)) * 3;
        const uint8_t* bits = floorMask + (y - gridY) * ((gridW + 7) / 8);
        if (d[0] || d[1] || d[2]) {
            for (int c = std::max(x, gridX); c < std::min(end, gridX + gridW); ++c) {
                const int k = c - gridX;
                if (!(bits[k >> 3] & (0x80 >> (k & 7)))) continue;
                const uint16_t p = out[c - x];
                const int r = std::clamp(((p >> 11) << 3) + d[0], 0, 255);
                const int g = std::clamp((((p >> 5) & 63) << 2) + d[1], 0, 255);
                const int b = std::clamp(((p & 31) << 3) + d[2], 0, 255);
                out[c - x] = uint16_t(((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3));
            }
        }
    }
    if (s.shineDx != noShine && y >= shineY && y < shineY + shineH) {
        const int center = shineCenterX + (shineSlopePermille * y) / 1000 + s.shineDx;
        const int first = std::max({x, shineX, center - shineHalf});
        const int last = std::min({end, shineX + shineW, center + shineHalf + 1});
        const uint8_t* row = shineMask + (y - shineY) * ((shineW + 1) / 2);
        for (int c = first; c < last; ++c) {
            const int k = c - shineX;
            const int m = (k & 1) ? (row[k >> 1] & 15) : (row[k >> 1] >> 4);
            if (!m) continue;
            const int a = shineProfile[c - center + shineHalf] * m / 15;  // 0-255
            out[c - x] = mix565(out[c - x], 0xffff, a);
        }
    }
    if (s.fade < 256) {
        for (int i = 0; i < w; ++i) out[i] = mix565(0, out[i], s.fade);
    }
}

struct Rect { int x, y, w, h; };

// Paint rect r of frame s through `write(x, y, w, rows, pixels)` using buffer.
template <class Write>
inline void paint(const Rect& r, const State& s, uint16_t* buffer, int capacity, Write&& write) {
    const int rows = std::max(1, capacity / r.w);
    for (int top = r.y; top < r.y + r.h; top += rows) {
        const int n = std::min(rows, r.y + r.h - top);
        for (int i = 0; i < n; ++i) composeRow(buffer + i * r.w, r.x, r.w, top + i, s);
        write(r.x, top, r.w, n, buffer);
    }
}

// Paint frame f, given what is already on screen (`shown`). Returns the new state.
template <class Write>
inline State show(int f, const State& shown, uint16_t* buffer, int capacity, Write&& write) {
    using namespace landing_art;
    const State s = State::at(f);
    if (s.fade != shown.fade) {
        paint({0, 0, side, side}, s, buffer, capacity, write);
        return s;
    }
    if (s.lightning != shown.lightning) paint({lightningX, lightningY, lightningW, lightningH}, s, buffer, capacity, write);
    if (s.shineDx != shown.shineDx) paint({shineX, shineY, shineW, shineH}, s, buffer, capacity, write);
    if (s.wink != shown.wink) paint({winkX, winkY, winkW, winkH}, s, buffer, capacity, write);
    if (s.grid != shown.grid) paint({gridX, gridY, gridW, gridH}, s, buffer, capacity, write);
    return s;
}

}  // namespace landing
