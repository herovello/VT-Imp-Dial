// Compile with c++ -std=c++11 -O2 -I<firmware asset folder> validate.cpp -o validate
#include "balor_picker.hpp"
#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <random>
#include <vector>

namespace {
constexpr int side = 360;
constexpr std::uint16_t backgroundA = 0x1265;
constexpr std::uint16_t backgroundB = 0xD7F0;
using Frame = std::array<std::uint16_t, side * side>;

// RC37: the title is drawn separately so it can follow the Fiendish Theme switch.
// The kit's checks run with the theme on ("Balor Mode"), the approved look.
void blit(std::uint16_t* dest, int x, int y, int n) {
    balor_picker::blitRow(dest, x, y, n);
    balor_picker::blitTitleRow(dest, x, y, n);
}

void require(bool ok, const char* what) {
    if (!ok) {
        std::cerr << "FAIL: " << what << '\n';
        std::exit(1);
    }
}

Frame whole(std::uint16_t background) {
    Frame f;
    f.fill(background);
    for (int y = 0; y < side; ++y)
        blit(f.data() + y * side, 0, y, side);
    return f;
}

void rangeCheck(const Frame& full, int x, int y, int n, std::uint16_t bg) {
    const int guard = 12;
    std::vector<std::uint16_t> buf(n + 2 * guard, bg);
    blit(buf.data() + guard, x, y, n);
    for (int i = -guard; i < n + guard; ++i) {
        const int sx = x + i;
        const bool onScreen = i >= 0 && i < n && sx >= 0 && sx < side && y >= 0 && y < side;
        const auto expected = onScreen ? full[y * side + sx] : bg;
        require(buf[i + guard] == expected, "partial-row clipping, row alignment or guard word");
    }
}
}

int main() {
    const Frame a = whole(backgroundA), b = whole(backgroundB);
    std::mt19937 rng(37);
    std::uniform_int_distribution<int> x(-400, 410), y(-20, 379), width(0, 500);
    for (int i = 0; i < 12000; ++i) {
        const bool alternate = i % 2 == 0;
        const int left = x(rng), top = y(rng), count = width(rng);
        rangeCheck(alternate ? a : b, left, top, count, alternate ? backgroundA : backgroundB);
    }
    for (int row = -1; row <= side; ++row) {
        rangeCheck(a, -8, row, side + 16, backgroundA);
        rangeCheck(b, 160, row, 0, backgroundB);
        rangeCheck(b, 42, row, 1, backgroundB);
    }

    int redCount = 0, redLeft = side, redRight = -1, redTop = side, redBottom = -1;
    int title = 0, back = 0, apply = 0, tealOnRim = 0;
    for (int py = 0; py < side; ++py) {
        for (int px = 0; px < side; ++px) {
            const int p = py * side + px;
            if (a[p] != b[p]) {
                using namespace balor_picker_data;
                const int tx = px - fiendishX, ty = py - fiendishY;
                const bool edge = tx >= 0 && ty >= 0 && tx < fiendishW && ty < fiendishH &&
                                  fiendishAlpha[ty * fiendishW + tx] > 0 && fiendishAlpha[ty * fiendishW + tx] < 255;
                if (edge) continue;  // RC37: anti-aliased title edges blend with what is beneath.
                require(a[p] == backgroundA && b[p] == backgroundB, "transparent pixel altered");
                continue;
            }
            const int r = ((a[p] >> 11) & 31) * 255 / 31;
            const int g = ((a[p] >> 5) & 63) * 255 / 63;
            const int blue = (a[p] & 31) * 255 / 31;
            if (r > 66 && r > g * 2 && r > blue * 1.5 && py < 245) {
                ++redCount;
                redLeft = std::min(px, redLeft);
                redRight = std::max(px, redRight);
                redTop = std::min(py, redTop);
                redBottom = std::max(py, redBottom);
            }
            const bool light = std::min({r, g, blue}) >= 160;
            if (light && py >= 229 && py < 279 && px >= 100 && px < 260) ++title;
            if (light && py >= 283 && py < 312) {
                if (px >= 76 && px < 162) ++back;
                if (px >= 194 && px < 284) ++apply;
            }
            const int dx = 2 * px - 359, dy = 2 * py - 359;
            if (dx*dx + dy*dy > 310*310 && g > 115 && blue > 82 && r * 2 < g) ++tealOnRim;
        }
    }
    require(redCount > 7500 && redLeft < 62 && redRight > 298 && redTop < 70 && redBottom > 208,
            "wide wing-to-wing, head-to-fists pose");
    require(title > 180, "large white Balor title below pose");
    require(back > 45 && apply > 45, "plain Back and Apply controls");
    require(tealOnRim < 12, "embedded fixed-color rim");
    std::cout << "PASS: clipping, transparency, size, labels and color-independent rim. "
              << "Red bounds: " << redLeft << ',' << redTop << ".." << redRight << ',' << redBottom << '\n';
}
