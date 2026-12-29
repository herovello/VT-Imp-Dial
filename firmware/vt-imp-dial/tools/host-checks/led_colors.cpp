// LED colour table, names, and the RGB / Tiamat cycle. From firmware/vt-imp-dial:
//   g++ -std=gnu++17 -Wall -Wextra -I. tools/host-checks/led_colors.cpp -o /tmp/led && /tmp/led
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include "ready_led_colors.hpp"

using namespace led_presets;
static int checks = 0, failures = 0;
#define CHECK(c, what) do { ++checks; if (!(c)) { ++failures; std::printf("FAIL: %s\n", what); } } while (0)

static const Scheme* find(const char* name) {
    for (const auto& s : schemes) if (!std::strcmp(s.name, name)) return &s;
    return nullptr;
}

int main() {
    // Saved choices from earlier versions must still be found.
    for (const char* name : {"Blue", "Green", "Teal", "Yellow", "Pink", "Red", "Purple", "None"})
        CHECK(find(name), name);
    const Scheme *rgb = find("RGB"), *blue = find("Blue");
    CHECK(rgb && blue, "RGB and Blue exist");
    if (!rgb || !blue) return 1;
    CHECK(!find("Navy") && !find("American Eagle"), "the two test colours are gone");
    CHECK(blue->rgb[0] == 0x0010a0u && blue->rgb[1] == 0x0018c0u && blue->rgb[2] == 0x0010a0u, "Blue is the navy shade");
    CHECK(!std::strcmp(displayName(*rgb, false), "RGB"), "RGB with the theme off");
    CHECK(!std::strcmp(displayName(*rgb, true), "Tiamat"), "Tiamat with the theme on");
    for (const auto& s : schemes) if (&s != rgb) {
        CHECK(displayName(s, true) == s.name, "only RGB is renamed");
        CHECK(!s.cycle, "only RGB cycles");
    }
    uint32_t out[3];
    CHECK(!screenColors(*find("None"), out), "None is dark");
    CHECK(screenColors(*find("Red"), out) && out[0] == 0x660000u && out[1] == 0x662222u, "Phoenix colours unchanged on screen");

    Cycle c;
    c.restart(1000);
    CHECK(!c.due(1299, true) && c.due(1300, true), "waits 300 ms");
    CHECK(!c.due(5000, false), "paused during a set or with cables moving");
    for (const char* name : {"Blue", "Green", "Teal", "Yellow", "Pink", "Red", "Purple", "Blue"}) {
        CHECK(!std::strcmp(c.scheme().name, name), "Phoenix order, None skipped");
        c.sent(2000, true);
    }
    const int step = c.step;
    c.sent(3000, false);
    CHECK(c.step == step && c.due(3300, true), "a failed colour is retried");
    c.sent(3300, false); c.sent(3600, false);
    CHECK(c.stopped() && !c.due(9000, true), "stops after three failures");
    c.restart(9000);
    CHECK(c.due(9300, true), "Apply or reconnect restarts it");
    c.restart(0xffffff00u);
    CHECK(!c.due(0xffffff10u, true) && c.due(0x100u, true), "clock wrap");
    std::printf("%d checks, %d failed\n", checks, failures);
    return failures != 0;
}
