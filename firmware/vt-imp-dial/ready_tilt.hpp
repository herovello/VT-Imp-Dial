#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <new>
#include "ready_rotation.hpp"
#ifdef ARDUINO_ARCH_ESP32
#include <esp_heap_caps.h>
#endif

// Draws the picture between quarter turns. Every face still composes an upright
// picture. While tilted, its pixels collect in a copy in external RAM, and one
// flush per frame redraws only the tiles of glass whose pixels changed, the rep
// number first. At a
// quarter turn (tilt 0) pixels go straight to the panel, as before.
namespace ready_tilt {

constexpr int side = ready_rotation::side, tile = 12, tiles = side / tile;
static_assert(side % tile == 0 && tiles <= 32);
static uint16_t* picture = nullptr;
static int tilt = 0;
static uint32_t changed[tiles];  // One bit per picture tile.
static bool anyChanged = false;

// A ring looks the same at every angle, so ready_face.hpp draws the progress
// ring straight onto the glass. While row is set the picture holds background
// where the ring goes: columns [first, end) of a row, and their mirror image.
struct Ring {
    void (*row)(uint16_t* out, int x, int end, int y) = nullptr;
    void (*columns)(int y, int& first, int& end) = nullptr;
    uint16_t background = 0;
};
static Ring ring;

inline void markAll() {
    std::fill_n(changed, tiles, uint32_t((uint64_t(1) << tiles) - 1));
    anyChanged = true;
}

// Follow with a full repaint. False when there is no memory for the picture.
inline bool begin(int steps) {
    if (steps && !picture) {
#ifdef ARDUINO_ARCH_ESP32
        picture = static_cast<uint16_t*>(heap_caps_malloc(side * side * sizeof(uint16_t),
                                                         MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
#else
        picture = new (std::nothrow) uint16_t[side * side];
#endif
        if (!picture) return false;
        std::memset(picture, 0, side * side * sizeof(uint16_t));
    }
    tilt = steps;
    markAll();
    return true;
}

template <class Display>
inline void write(Display& lcd, int x, int y, uint16_t* pixels, int w, int h) {
    if (!tilt) { lcd.draw16bitRGBBitmap(x, y, pixels, w, h); return; }
    for (int row = 0; row < h; ++row) {
        uint16_t* saved = picture + (y + row) * side + x;
        uint16_t* source = pixels + row * w;
        if (ring.row) {
            int first, end;
            ring.columns(y + row, first, end);
            for (int c = std::max(x, first); c < std::min(x + w, end); ++c) source[c - x] = ring.background;
            for (int c = std::max(x, side - end); c < std::min(x + w, side - first); ++c) source[c - x] = ring.background;
        }
        if (!std::memcmp(saved, source, w * sizeof(*source))) continue;
        for (int p = 0; p < w;) {
            const int column = (x + p) / tile;
            const int n = std::min(w - p, tile - (x + p) % tile);
            if (std::memcmp(saved + p, source + p, n * sizeof(*source))) {
                std::memcpy(saved + p, source + p, n * sizeof(*source));
                changed[(y + row) / tile] |= uint32_t(1) << column;
                anyChanged = true;
            }
            p += n;
        }
    }
}

__attribute__((always_inline)) inline uint32_t mix(uint32_t a, uint32_t b, uint32_t t) {  // t is 0-32
    return ((a * (32 - t) + b * t) >> 5) & 0x07e0f81fu;
}
__attribute__((always_inline)) inline uint32_t spread(uint16_t p) { return (p | uint32_t(p) << 16) & 0x07e0f81fu; }

// One row of glass from column x, sampling the picture between its pixels.
#ifdef ARDUINO_ARCH_ESP32
__attribute__((optimize("O3")))
#endif
inline void sampleRow(uint16_t* out, int x, int y, int w, ready_rotation::Turn r) {
    const int64_t dx = 2 * x - (side - 1), dy = 2 * y - (side - 1), middle = int64_t(side - 1) << 16;
    int32_t u = int32_t((dx * r.cos + dy * r.sin + middle) >> 1);
    int32_t v = int32_t((dy * r.cos - dx * r.sin + middle) >> 1);
    for (int i = 0; i < w; ++i, u += r.cos, v -= r.sin) {
        const int c = u >> 16, l = v >> 16;
        if (unsigned(c) >= unsigned(side - 1) || unsigned(l) >= unsigned(side - 1)) {
            // The last half pixel at the rim, or beyond the round glass.
            out[i] = picture[std::clamp(l, 0, side - 1) * side + std::clamp(c, 0, side - 1)];
            continue;
        }
        const uint16_t* p = picture + l * side + c;
        const uint16_t a = p[0], b = p[1], d = p[side], e = p[side + 1];
        if (a == b && a == d && a == e) { out[i] = a; continue; }
        const uint32_t s = (u >> 11) & 31, t = (v >> 11) & 31;
        const uint32_t m = mix(mix(spread(a), spread(b), s), mix(spread(d), spread(e), s), t);
        out[i] = uint16_t(m | m >> 16);
    }
}

// Columns of tiles on each row that touch the round glass.
inline const std::array<int, 2>& onGlass(int row) {
    static const auto edges = [] {
        std::array<std::array<int, 2>, tiles> out{};
        constexpr int radius = side / 2;
        for (int r = 0; r < tiles; ++r) {
            const int top = r * tile, away = std::max({0, top - radius, radius - top - tile});
            int half = radius;
            while (half > 0 && (half - 1) * (half - 1) + away * away >= radius * radius) --half;
            out[r] = {(radius - half) / tile, (radius + half + tile - 1) / tile};
        }
        return out;
    }();
    return edges[row];
}

// Whether a picture tile, turned, touches a tile of glass. dx and dy are the
// distances between their centres; c and s the turn in 1/256 units. Both
// squares get a pixel of margin because a sample reads its neighbours.
inline bool touches(int dx, int dy, int c, int s) {
    constexpr int half = tile / 2 + 1;
    const int reach = half * (257 + c + std::abs(s));
    return std::abs(dx) * 256 < reach && std::abs(dy) * 256 < reach &&
           std::abs(dx * c + dy * s) < reach && std::abs(dy * c - dx * s) < reach;
}

// Sample a window of glass, add the ring, and send it.
template <class Display>
inline void sendWindow(Display& lcd, uint16_t* buffer, int x, int y, int w, int h, ready_rotation::Turn r) {
    for (int i = 0; i < h; ++i) {
        uint16_t* out = buffer + i * w;
        sampleRow(out, x, y + i, w, r);
        if (ring.row) ring.row(out, x, x + w, y + i);
    }
    lcd.draw16bitRGBBitmap(x, y, buffer, w, h);
}

// Send the changes in picture rows [top, bottom). buffer holds at least
// side*tile pixels. Tiles of glass marked in sent are skipped, then marked.
template <class Display>
inline void send(Display& lcd, uint16_t* buffer, int capacity, int top, int bottom,
                 uint32_t* sent = nullptr) {
    if (!tilt || !anyChanged) return;
    const auto r = ready_rotation::turn(tilt);
    const int cos8 = r.cos >> 8, sin8 = r.sin / 256;
    uint32_t glass[tiles] = {};
    for (int row = top / tile; row < (bottom + tile - 1) / tile; ++row) {
        for (uint32_t bits = changed[row]; bits; bits &= bits - 1) {
            const int column = __builtin_ctz(bits);
            const int px = column * tile + tile / 2 - side / 2, py = row * tile + tile / 2 - side / 2;
            const int gx = (px * cos8 - py * sin8) >> 8, gy = (px * sin8 + py * cos8) >> 8;
            const int c0 = (gx + side / 2) / tile, l0 = (gy + side / 2) / tile;
            for (int l = std::max(0, l0 - 2); l <= std::min(tiles - 1, l0 + 2); ++l)
                for (int c = std::max(0, c0 - 2); c <= std::min(tiles - 1, c0 + 2); ++c)
                    if (touches(c * tile + tile / 2 - side / 2 - gx, l * tile + tile / 2 - side / 2 - gy, cos8, sin8))
                        glass[l] |= uint32_t(1) << c;
        }
        changed[row] = 0;
    }
    for (int row = 0; row < tiles; ++row) {
        if (sent) {
            glass[row] &= ~sent[row];
            sent[row] |= glass[row];
        }
        const auto& edge = onGlass(row);
        for (int c = edge[0]; c < edge[1];) {
            if (!(glass[row] >> c & 1)) { ++c; continue; }
            int end = c + 1;
            while (end < edge[1] && (glass[row] >> end & 1)) ++end;
            const int w = (end - c) * tile, rows = std::min(tile, capacity / w);
            for (int y = 0; y < tile; y += rows)
                sendWindow(lcd, buffer, c * tile, row * tile + y, w, std::min(rows, tile - y), r);
            c = end;
        }
    }
}

// Send everything that changed. The rep number and weight go first.
constexpr int numberTop = 118, numberBottom = 216;
template <class Display>
inline void flush(Display& lcd, uint16_t* buffer, int capacity) {
    if (!tilt || !anyChanged) return;
    uint32_t sent[tiles] = {};
    send(lcd, buffer, capacity, numberTop, numberBottom, sent);
    send(lcd, buffer, capacity, 0, side, sent);
    anyChanged = false;
}

}  // namespace ready_tilt
