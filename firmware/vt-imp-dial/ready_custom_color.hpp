#pragma once

#include <algorithm>
#include <cstdint>
#include "ready_led_colors.hpp"

// The Custom entry at the end of the LED color list, and the steps for making
// it. The trainer is sent three colors once and rotates through them by itself,
// so a steady color is the same color three times.
namespace custom_color {

constexpr int hues = 36, shades = 21, fullShade = 10, slots = 3;
constexpr float ledBrightness = 0.4f;  // The same as every other choice.
constexpr uint32_t playMs = 700;       // Preview pace; the trainer has its own.
constexpr const char* name = "Custom", *storageKey = "led-custom";
constexpr int listIndex = led_presets::count;       // After the fixed colors.
constexpr int choices = led_presets::count + 1;

// hue: 10 degree steps clockwise from red. shade: near black, full, then white.
struct Pick {
    uint8_t hue = 0, shade = fullShade;
    bool operator==(const Pick& o) const { return hue == o.hue && shade == o.shade; }
};

// Channel mix with t in 1/1000.
inline uint32_t mix(uint32_t a, uint32_t b, int t) {
    uint32_t out = 0;
    for (int shift = 0; shift <= 16; shift += 8) {
        const int from = (a >> shift) & 255, to = (b >> shift) & 255;
        out |= uint32_t((from * (1000 - t) + to * t + 500) / 1000) << shift;
    }
    return out;
}

inline uint32_t hueColor(int degrees) {
    degrees = ((degrees % 360) + 360) % 360;
    const int ramp = (degrees % 60) * 255 / 60;
    const uint32_t up = uint32_t(ramp), down = uint32_t(255 - ramp);
    switch (degrees / 60) {
        case 0: return 0xff0000u | up << 8;
        case 1: return down << 16 | 0x00ff00u;
        case 2: return 0x00ff00u | up;
        case 3: return down << 8 | 0x0000ffu;
        case 4: return up << 16 | 0x0000ffu;
        default: return 0xff0000u | down;
    }
}

// position: 0 darkest, 500 the full color, 1000 white. LEDs cannot show a dark
// color, only a dim one, so the dark end stops well above black.
inline uint32_t shadeColor(uint32_t full, int position) {
    if (position <= 500) return mix(0, full, 250 + position * 750 / 500);
    return mix(full, 0xffffffu, (position - 500) * 2);
}

inline uint32_t color(const Pick& p) { return shadeColor(hueColor(p.hue * 10), p.shade * 1000 / (shades - 1)); }

struct Choice {
    bool set = false, rotating = false;
    Pick picks[slots] = {{0, fullShade}, {12, fullShade}, {24, fullShade}};

    bool operator==(const Choice& o) const {
        return set == o.set && rotating == o.rotating && picks[0] == o.picks[0] && picks[1] == o.picks[1] && picks[2] == o.picks[2];
    }
    uint32_t color(int slot) const { return custom_color::color(picks[rotating ? slot : 0]); }

    // Bit 31: saved. Bit 30: rotating. Then ten bits for each color.
    uint32_t packed() const {
        uint32_t out = 1u << 31 | uint32_t(rotating) << 30;
        for (int i = 0; i < slots; ++i) out |= uint32_t(picks[i].hue * shades + picks[i].shade) << (10 * i);
        return out;
    }
    static Choice restore(uint32_t value) {
        Choice out;
        if (!(value >> 31)) return out;
        for (int i = 0; i < slots; ++i) {
            const int code = (value >> (10 * i)) & 1023;
            if (code >= hues * shades) return {};
            out.picks[i] = {uint8_t(code / shades), uint8_t(code % shades)};
        }
        out.set = true;
        out.rotating = value >> 30 & 1;
        return out;
    }

    led_presets::Scheme scheme() const {
        led_presets::Scheme out{name, {color(0), color(1), color(2)}, ledBrightness};
        // Drawn brighter than the presets, and never too dark to see, so the
        // ring is recognizable as the color that was picked.
        for (int i = 0; i < slots; ++i) {
            int peak = 1;
            for (int shift = 0; shift <= 16; shift += 8) peak = std::max(peak, int((out.rgb[i] >> shift) & 255));
            out.screen[i] = mix(0, out.rgb[i], std::max(720, 96 * 1000 / peak));
        }
        return out;
    }
};

// Red, white and blue, for a dial that had the American Eagle test color saved.
inline Choice eagle() {
    Choice out;
    out.set = out.rotating = true;
    out.picks[1] = {0, shades - 1};
    return out;
}

inline led_presets::Scheme schemeAt(int index, const Choice& custom) {
    return index == listIndex ? custom.scheme() : led_presets::schemes[index];
}

enum class Step : uint8_t { Kind, Color, Shade, Preview };

struct Editor {
    Step step = Step::Kind;
    int slot = 0;
    int playing = 0;      // The color showing in the preview.
    bool single = false;  // Changing one color from the preview.
    Choice draft;
    Pick before;

    bool operator==(const Editor& o) const {
        return step == o.step && slot == o.slot && playing == o.playing && draft == o.draft;
    }

    void begin(const Choice& saved) {
        *this = {};
        draft = saved;
    }
    Pick& pick() { return draft.picks[slot]; }
    const Pick& pick() const { return draft.picks[slot]; }

    void turn(int direction) {
        if (step == Step::Kind) draft.rotating = direction > 0;
        else if (step == Step::Color) pick().hue = uint8_t((pick().hue + direction + hues) % hues);
        else if (step == Step::Shade) pick().shade = uint8_t(std::clamp(int(pick().shade) + direction, 0, shades - 1));
    }
    // True when the choice is finished and should be saved.
    bool next() {
        switch (step) {
        case Step::Kind: slot = 0; step = Step::Color; return false;
        case Step::Color: step = Step::Shade; return false;
        case Step::Shade:
            if (!draft.rotating) return true;
            if (!single && slot + 1 < slots) { ++slot; step = Step::Color; }
            else preview();
            return false;
        case Step::Preview: return true;
        }
        return false;
    }
    // True when there is no earlier step, so the chooser closes.
    bool back() {
        switch (step) {
        case Step::Kind: return true;
        case Step::Color:
            if (single) { pick() = before; preview(); }
            else if (slot) { --slot; step = Step::Shade; }
            else step = Step::Kind;
            break;
        case Step::Shade: step = Step::Color; break;
        case Step::Preview: slot = slots - 1; step = Step::Shade; break;
        }
        return false;
    }
    void change(int which) {
        if (step != Step::Preview || which < 0 || which >= slots) return;
        slot = which;
        before = pick();
        single = true;
        step = Step::Color;
    }
    void preview() { single = false; playing = 0; step = Step::Preview; }
    // The last button on this step finishes the chooser.
    bool saves() const { return step == Step::Preview || (step == Step::Shade && !draft.rotating); }
};

}  // namespace custom_color
