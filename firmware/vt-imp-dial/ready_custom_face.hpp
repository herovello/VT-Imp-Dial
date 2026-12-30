#pragma once

#include <array>
#include <cmath>
#include <cstdint>
#ifdef ARDUINO_ARCH_ESP32
#include <esp_heap_caps.h>
#endif
#include "ready_custom_color.hpp"

// Shapes the custom color screens draw beneath their text: a wide ring at the
// edge and flat rounded shapes. ready_face.hpp composes them row by row with
// everything else, so they pass through the same partial updates and rotation.
namespace custom_face {

constexpr int side = 360;
constexpr uint32_t background = 0x181b19;
static uint16_t (*rgb565)(uint32_t) = nullptr;  // Set by ready_face.hpp.

// Every pixel that a ring can touch: angle in degrees clockwise from the top
// (low 9 bits) and distance beyond innermost in fifths of a pixel (high 7).
constexpr int innermost = 149, outermost = 174;
struct Table {
    uint16_t* cells = nullptr;
    bool tried = false;
    uint16_t rowStart[side + 1] = {};
    uint8_t first[side] = {}, end[side] = {};  // Left span; the right one mirrors it.
};
inline Table& table() { static Table t; return t; }

inline bool prepareTable() {
    auto& t = table();
    if (t.tried) return t.cells;
    t.tried = true;
    int total = 0;
    for (int row = 0; row < side; ++row) {
        const int dy = 2 * row - (side - 1);
        int first = 0, end = 0;
        for (int col = 0; col < side / 2; ++col) {
            const int dx = 2 * col - (side - 1), squared = dx * dx + dy * dy;
            if (squared <= 4 * innermost * innermost) break;
            if (squared >= 4 * (outermost + 1) * (outermost + 1)) { first = end = col + 1; continue; }
            end = col + 1;
        }
        t.first[row] = uint8_t(first);
        t.end[row] = uint8_t(end);
        t.rowStart[row] = uint16_t(total);
        total += 2 * (end - first);
    }
    t.rowStart[side] = uint16_t(total);
#ifdef ARDUINO_ARCH_ESP32
    t.cells = static_cast<uint16_t*>(heap_caps_malloc(total * sizeof(uint16_t), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
#else
    t.cells = new uint16_t[total];
#endif
    if (!t.cells) return false;
    for (int row = 0; row < side; ++row) {
        const float dy = row - 179.5f;
        int index = t.rowStart[row];
        for (int pass = 0; pass < 2; ++pass) {
            const int from = pass ? side - t.end[row] : t.first[row], to = pass ? side - t.first[row] : t.end[row];
            for (int col = from; col < to; ++col, ++index) {
                const float dx = col - 179.5f;
                int degree = int(std::atan2(dx, -dy) * 57.2957795f + 360.f) % 360;
                const int beyond = std::clamp(int((std::sqrt(dx * dx + dy * dy) - innermost) * 5 + 0.5f), 0, 127);
                t.cells[index] = uint16_t(degree | beyond << 9);
            }
        }
    }
    return true;
}

// A disc is a square whose corner radius is half its side.
struct Shape { float x, y, halfWidth, halfHeight, radius; uint16_t color; };
inline Shape disc(float x, float y, float r, uint32_t color) { return {x, y, r, r, r, rgb565(color)}; }
inline Shape box(float x, float y, float w, float h, float r, uint32_t color) { return {x, y, w / 2, h / 2, r, rgb565(color)}; }

struct Scene {
    bool ring = false;
    float inside = 150, outside = 174;
    std::array<uint16_t, 360> colors{};
    std::array<Shape, 16> shapes{};
    int count = 0;
    void add(const Shape& s) { if (count < int(shapes.size())) shapes[count++] = s; }
};
static Scene scene;

inline uint16_t blend(uint16_t under, uint16_t over, float amount) {
    const int t = int(amount * 32 + 0.5f);
    if (t >= 32) return over;
    const auto channel = [&](int shift, int mask) {
        const int a = (under >> shift) & mask, b = (over >> shift) & mask;
        return uint16_t((a + (b - a) * t / 32) << shift);
    };
    return channel(11, 31) | channel(5, 63) | channel(0, 31);
}

inline void ringRow(uint16_t* out, int x, int end, int row) {
    const auto& t = table();
    if (!t.cells) return;
    const int length = t.end[row] - t.first[row];
    const int in = int((scene.inside - innermost) * 5), rim = int((scene.outside - innermost) * 5);
    const uint16_t under = rgb565(background);
    for (int pass = 0; pass < 2; ++pass) {
        const int from = pass ? side - t.end[row] : t.first[row], to = pass ? side - t.first[row] : t.end[row];
        const uint16_t* cells = t.cells + t.rowStart[row] + (pass ? length : 0) - from;
        for (int col = std::max(x, from); col < std::min(end, to); ++col) {
            // Full color inside the edge, fading over the one pixel across it.
            const int beyond = cells[col] >> 9, depth = std::min(beyond - in, rim - beyond) + 3;
            if (depth <= 0) continue;
            const uint16_t color = scene.colors[cells[col] & 511];
            out[col - x] = depth >= 5 ? color : blend(under, color, depth * 0.2f);
        }
    }
}

inline void shapeRow(uint16_t* out, int x, int end, int row, const Shape& s) {
    const float dy = std::fabs(row - s.y);
    if (dy >= s.halfHeight + 1) return;
    const int from = std::max(x, int(s.x - s.halfWidth) - 1), to = std::min(end, int(s.x + s.halfWidth) + 3);
    const float corner = dy - (s.halfHeight - s.radius);
    for (int col = from; col < to; ++col) {
        const float across = std::fabs(col - s.x) - (s.halfWidth - s.radius);
        const float distance = across > 0 && corner > 0 ? std::sqrt(across * across + corner * corner) - s.radius
                                                        : std::max(across, corner) - s.radius;
        const float amount = 0.5f - distance;
        if (amount <= 0) continue;
        out[col - x] = amount >= 1 ? s.color : blend(out[col - x], s.color, amount);
    }
}

inline void row(uint16_t* out, int x, int end, int y, bool includesRim) {
    if (scene.ring && includesRim) ringRow(out, x, end, y);
    for (int i = 0; i < scene.count; ++i) shapeRow(out, x, end, y, scene.shapes[i]);
}

struct Point { float x, y; };
inline Point at(float degrees, float radius) {
    const float a = degrees * 0.01745329252f;
    return {179.5f + radius * std::sin(a), 179.5f - radius * std::cos(a)};
}

// The shade ring runs 288 degrees clockwise from dark, lower left, to white.
constexpr int shadeStart = 216, shadeSweep = 288;
constexpr float ringMiddle = 162, markerRadius = 17.5f;
inline float markerDegrees(const custom_color::Editor& e) {
    return e.step == custom_color::Step::Color ? e.pick().hue * 10.f
        : float(shadeStart) + float(shadeSweep) * e.pick().shade / (custom_color::shades - 1);
}

constexpr uint32_t light = 0xf3f4ed, pillFill = 0xe2e5dd, outline = 0x4c514d, focusFill = 0x262f29, focusLine = 0x98cdbb;

// Rebuild the shapes for one frame. The ring's colors are kept while they match.
inline void build(const custom_color::Editor& e, bool heads) {
    using custom_color::Step;
    using namespace custom_color;
    scene.count = 0;
    scene.ring = prepareTable();
    const auto thirds = [&](int degree) { return degree < 60 || degree >= 300 ? 0 : degree < 180 ? 1 : 2; };
    const uint32_t full = hueColor(e.pick().hue * 10);
    if (e.step == Step::Kind) { scene.inside = 161; scene.outside = 167; }
    else { scene.inside = 150; scene.outside = 174; }
    for (int d = 0; scene.ring && d < 360; ++d) {
        uint32_t c = background;
        if (e.step == Step::Kind) c = color(e.draft.picks[e.draft.rotating ? thirds(d) : 0]);
        else if (e.step == Step::Color) c = hueColor(d);
        else if (e.step == Step::Shade) {
            const int along = (d - shadeStart + 360) % 360;
            if (along <= shadeSweep) c = shadeColor(full, along * 1000 / shadeSweep);
        } else c = color(e.draft.picks[e.playing]);
        scene.colors[d] = rgb565(c);
    }
    if (e.step == Step::Kind) {
        for (int i = 0; i < 2; ++i) {
            const float x = i ? 244 : 116;
            const bool focused = e.draft.rotating == bool(i);
            scene.add(box(x, 167.5f, 112, 87, 16, focused ? focusLine : outline));
            scene.add(box(x, 167.5f, focused ? 109 : 110, focused ? 84 : 85, focused ? 14.5f : 15, focused ? focusFill : background));
        }
        if (!heads) {
            scene.add(disc(116, 152, 18, color(e.draft.picks[0])));
            for (int i = 0; i < slots; ++i) scene.add(disc(216 + 28 * i, 152, 12, color(e.draft.picks[i])));
        }
    } else if (e.step == Step::Preview) {
        for (int i = 0; !heads && i < slots; ++i) {
            const uint32_t c = color(e.draft.picks[i]);
            if (i != e.playing) { scene.add(disc(100 + 80 * i, 160, 20, mix(background, c, 450))); continue; }
            scene.add(disc(100 + 80 * i, 160, 35, light));
            scene.add(disc(100 + 80 * i, 160, 31.5f, background));
            scene.add(disc(100 + 80 * i, 160, 29, c));
        }
    } else {
        const uint32_t c = color(e.pick());
        if (e.step == Step::Shade) for (int i = 0; i < 2; ++i) {
            const auto p = at(shadeStart + (i ? shadeSweep : 0), ringMiddle);
            scene.add(disc(p.x, p.y, 12, shadeColor(full, i ? 1000 : 0)));
        }
        if (!heads) scene.add(disc(180, e.draft.rotating ? 153 : 164, e.draft.rotating ? 36 : 42, c));
        for (int i = 0; e.draft.rotating && i < slots; ++i) {
            const float x = 156 + 24 * i;
            const bool done = e.single || i < e.slot;
            if (i == e.slot) {
                scene.add(disc(x, 210, 10.5f, light));
                scene.add(disc(x, 210, 8, background));
                scene.add(disc(x, 210, 6.5f, c));
            } else {
                scene.add(disc(x, 210, 7.5f, done ? color(e.draft.picks[i]) : 0x7c827du));
                if (!done) scene.add(disc(x, 210, 6, background));
            }
        }
        const auto p = at(markerDegrees(e), ringMiddle);
        scene.add(disc(p.x, p.y, markerRadius, 0x080a09));
        scene.add(disc(p.x, p.y, 15, light));
        scene.add(disc(p.x, p.y, 11, c));
    }
    scene.add(box(242.5f, 268, 92, 40, 19.5f, pillFill));
}

// The Custom entry of the LED color list: a thin rainbow until one is saved,
// then a dot for each color beside the name.
inline void buildListEntry(const custom_color::Choice& c) {
    scene.count = 0;
    scene.ring = !c.set && prepareTable();
    if (!c.set) {
        scene.inside = 161; scene.outside = 167;
        for (int d = 0; d < 360; ++d)
            scene.colors[d] = rgb565(custom_color::mix(background, custom_color::hueColor(d), 750));
        scene.add(box(242.5f, 268, 92, 40, 19.5f, pillFill));
    } else if (!c.rotating) scene.add(disc(252, 167, 8, c.color(0)));
    else for (int i = 0; i < custom_color::slots; ++i) scene.add(disc(248 + 17 * i, 167, 6.5f, c.color(i)));
}

inline void clear() { scene.count = 0; scene.ring = false; }

}  // namespace custom_face
