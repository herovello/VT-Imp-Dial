#pragma once
#include "balor_picker_data.hpp"
#include <algorithm>
#include <cstdint>

namespace balor_picker {

// Paint onto the active RGB565 stripe. dest[0] is screen column x at row y.
// The selected LED rim and dynamic status/footer are supplied by the caller.
inline void blitRow(uint16_t* dest, int x, int y, int count) {
    using namespace balor_picker_data;
    if (count <= 0 || y < top || y >= bottom) return;
    const int row = y - top;
    const int origin = left[row];
    const int begin = std::max(x, origin);
    const int end = std::min(x + count, origin + offsets[row + 1] - offsets[row]);
    if (begin >= end) return;
    const uint8_t* src = pixels + offsets[row] + (begin - origin);
    for (int column = begin; column < end; ++column) {
        const uint8_t index = *src++;
        if (index) dest[column - x] = palette[index];
    }
}

// V1: the "Balor Mode" title is an alpha mask blended in the title ink over
// whatever the stripe already holds (the poster leaves the title box empty).
inline void blitTitleRow(uint16_t* dest, int x, int y, int count) {
    using namespace balor_picker_data;
    if (count <= 0 || y < fiendishY || y >= fiendishY + fiendishH) return;
    const int begin = std::max(x, fiendishX), end = std::min(x + count, fiendishX + fiendishW);
    const uint8_t* src = fiendishAlpha + (y - fiendishY) * fiendishW + (begin - fiendishX);
    const int ir = titleInk >> 11, ig = (titleInk >> 5) & 63, ib = titleInk & 31;
    for (int column = begin; column < end; ++column) {
        const int a = *src++;
        if (!a) continue;
        uint16_t& d = dest[column - x];
        const int r = d >> 11, g = (d >> 5) & 63, b = d & 31;
        const int k = 255 - a;
        d = static_cast<uint16_t>((((ir * a + r * k + 127) / 255) << 11) |
                                  (((ig * a + g * k + 127) / 255) << 5) |
                                  ((ib * a + b * k + 127) / 255));
    }
}

inline const char* titleText() { return balor_picker_data::fiendishText; }

} // namespace balor_picker
