// Start-up backlight checks: the light must stay off until the cleared screen
// has had time to replace what the panel memory held at power-on.
// Build and run from the sketch folder:
//   g++ -std=gnu++17 -Itools/host-checks/panel-stub -I. tools/host-checks/startup.cpp -o /tmp/startup && /tmp/startup
// Simulated pin and clock, not the physical dial.
#include "panel.hpp"
#include <cstdio>

static int failures = 0, checks = 0;
#define CHECK(cond, text) do { ++checks; if (!(cond)) { ++failures; std::printf("FAIL %s\n", text); } } while (0)

static bool darkSoFar() {
    for (const auto& l : lights) if (l.duty) return false;
    return !lights.empty();
}

int main() {
    using namespace ready_panel;
    for (int mode = 0; mode < 3; ++mode) {  // PWM, no PWM channel, PWM that stops accepting writes.
        lights.clear();
        attachWorks = mode != 1;
        writeWorks = mode != 2;
        CHECK(begin(80), "panel starts");
        CHECK(darkSoFar(), "dark until a picture is drawn");
        for (int level = 64; level <= 256; level += 64) light(level);
        int last = 0;
        bool early = false, dimmed = false;
        for (const auto& l : lights) {
            if (l.duty && l.at - clearedAtMs < settleMs) early = true;
            if (l.duty < last) dimmed = true;
            last = l.duty;
        }
        CHECK(!early, "no light before the panel settles");
        CHECK(!dimmed, "light only rises");
        CHECK(last == (mode ? 255 : 204), "ends at the chosen brightness");
    }
    std::printf("%d checks, %d failures\n", checks, failures);
    return failures != 0;
}
