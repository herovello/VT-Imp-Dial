// RC33: the trainer LED colour presets, written into the dial. These are the
// same names, values and order RC32 used, so saved choices still match. The
// build no longer downloads anything to make this table.
#pragma once
#include <stdint.h>

namespace led_presets {
struct Scheme { const char* name; uint32_t rgb[3]; float brightness; };
static constexpr Scheme schemes[] = {
    {"Blue", {0x00a8ddu, 0x00cffcu, 0x5ddffcu}, 0.4f},
    {"Green", {0x7dc147u, 0xa1d86au, 0xbae094u}, 0.4f},
    {"Teal", {0x3e9ab7u, 0x83bed1u, 0xc2dfe8u}, 0.4f},
    {"Yellow", {0xff9051u, 0xffd647u, 0xffb700u}, 0.4f},
    {"Pink", {0xff004cu, 0xff238cu, 0xff8c8cu}, 0.4f},
    {"Red", {0xff0000u, 0xff5555u, 0xffaaaau}, 0.4f},
    {"Purple", {0x8800ffu, 0xaa55ffu, 0xddaaffu}, 0.4f},
    {"None", {0x000000u, 0x000000u, 0x000000u}, 0.4f},
};
}  // namespace led_presets
