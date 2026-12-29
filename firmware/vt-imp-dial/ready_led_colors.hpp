// RC33: the trainer LED colour presets, written into the dial. The Phoenix
// colours keep the same names and values RC32 used, so saved choices still
// match. The build no longer downloads anything to make this table.
#pragma once
#include <stddef.h>
#include <stdint.h>

namespace led_presets {
// To add a colour, add a line: a name, three 0xRRGGBB values (the trainer shows
// all three at once) and a brightness from 0 to 1. The choice is saved by name,
// so lines can be added or reordered, but renaming one resets it for its users.
struct Scheme {
    const char* name;
    uint32_t rgb[3];
    float brightness;
    // Colours for the dial's own screen. All zero: rgb dimmed by brightness.
    uint32_t screen[3] = {};
    bool cycle = false;                  // The trainer steps through cycleOrder.
    const char* fiendishName = nullptr;  // Shown with Fiendish Theme on; never saved.
};
static constexpr Scheme schemes[] = {
    {"Blue", {0x00a8ddu, 0x00cffcu, 0x5ddffcu}, 0.4f},
    {"Green", {0x7dc147u, 0xa1d86au, 0xbae094u}, 0.4f},
    {"Teal", {0x3e9ab7u, 0x83bed1u, 0xc2dfe8u}, 0.4f},
    {"Yellow", {0xff9051u, 0xffd647u, 0xffb700u}, 0.4f},
    {"Pink", {0xff004cu, 0xff238cu, 0xff8c8cu}, 0.4f},
    {"Red", {0xff0000u, 0xff5555u, 0xffaaaau}, 0.4f},
    {"Purple", {0x8800ffu, 0xaa55ffu, 0xddaaffu}, 0.4f},
    // V1.1: these three are not Phoenix presets. LEDs cannot show a dark colour,
    // only a dim one, so Navy is a deep blue with almost no green in it.
    {"Navy", {0x0010a0u, 0x0018c0u, 0x0010a0u}, 0.4f, {0x24409cu, 0x2c4cb0u, 0x24409cu}},
    {"American Eagle", {0xff0000u, 0xffffffu, 0x0000ffu}, 0.4f, {0xb8202cu, 0xd8dbd9u, 0x2c4cb0u}},
    {"RGB", {0xff0000u, 0x00ff00u, 0x0000ffu}, 0.4f, {0xb8202cu, 0x209c40u, 0x2c50c8u}, true, "Tiamat"},
    {"None", {0x000000u, 0x000000u, 0x000000u}, 0.4f},
};
constexpr int count = sizeof(schemes) / sizeof(schemes[0]);

inline const char* displayName(const Scheme& scheme, bool fiendish) {
    return fiendish && scheme.fiendishName ? scheme.fiendishName : scheme.name;
}

// Fills the three colours the dial draws. Returns false when they are all off.
inline bool screenColors(const Scheme& scheme, uint32_t (&out)[3]) {
    const bool own = scheme.screen[0] || scheme.screen[1] || scheme.screen[2];
    for (int i = 0; i < 3; ++i) {
        out[i] = own ? scheme.screen[i] : 0;
        for (int shift = 0; !own && shift <= 16; shift += 8) {
            const uint32_t channel = (scheme.rgb[i] >> shift) & 0xff;
            out[i] |= static_cast<uint32_t>(channel * scheme.brightness + 0.5f) << shift;
        }
    }
    return out[0] || out[1] || out[2];
}

// RGB / Tiamat: Phoenix's Disco Mode. The same seven presets, in the same order
// and at the same pace, sent by the Bluetooth task while no set is running.
constexpr int cycleOrder[] = {0, 1, 2, 3, 4, 5, 6};
constexpr int cycleLength = sizeof(cycleOrder) / sizeof(cycleOrder[0]);
constexpr uint32_t cycleMs = 300;

struct Cycle {
    static constexpr int maxFailures = 3;
    uint32_t lastMs = 0;
    int step = 0;
    int failures = 0;

    void restart(uint32_t now) { lastMs = now; step = 0; failures = 0; }
    bool stopped() const { return failures >= maxFailures; }
    bool due(uint32_t now, bool quiet) const { return quiet && !stopped() && now - lastMs >= cycleMs; }
    const Scheme& scheme() const { return schemes[cycleOrder[step]]; }
    void sent(uint32_t now, bool ok) {
        lastMs = now;
        if (ok) { failures = 0; step = (step + 1) % cycleLength; }
        else ++failures;
    }
};
}  // namespace led_presets
