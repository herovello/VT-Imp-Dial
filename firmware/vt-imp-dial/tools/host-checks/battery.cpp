// Host check for the battery stages. From the firmware folder:
//   g++ -std=c++17 -Wall -Wextra -Itools/host-checks/battery-stub -I. tools/host-checks/battery.cpp -o /tmp/battery && /tmp/battery
#include <cstdio>
#include "ready_battery.hpp"

static int failures = 0;
static void check(const char* what, int got, int want) {
    std::printf("%s  %s: %d\n", got == want ? "ok  " : "FAIL", what, got);
    if (got != want) { ++failures; std::printf("      expected %d\n", want); }
}
static uint32_t now = 1;
// One reading a second, like the dial.
static int run(ready_battery::Reader& b, unsigned railMv, int seconds) {
    hostPinMv = railMv / 2;
    int last = 0;
    while (seconds--) { now += 1000; last = b.poll(now); }
    return last;
}

int main() {
    using namespace ready_battery;
    Reader b;
    check("a charged battery reading 4092 mV (89%) is full", run(b, 4092, 60), 4);
    check("plugged in shows USB", run(b, 5000, 3600), external);
    check("unplugged shows bars at once", run(b, 4092, 1), 4);
    check("4000 mV (78%)", run(b, 4000, 60), 3);
    check("3780 mV (47%)", run(b, 3780, 60), 2);
    check("3620 mV (23%)", run(b, 3620, 60), 1);
    check("3480 mV (7%)", run(b, 3480, 60), 0);
    check("out of range", run(b, 2000, 5), unknown);

    // Exact floors on a fresh reading, then no flicker around one.
    const int floors[] = {10, 30, 55, 80};
    for (int i = 0; i < 4; ++i) {
        check("floor", stageFor(floors[i], unknown), i + 1);
        check("just below floor", stageFor(floors[i] - 1, unknown), i);
    }
    check("dips to 79: three bars", stageFor(79, 4), 3);
    check("back to 81: still three", stageFor(81, 3), 3);
    check("83: four again", stageFor(83, 3), 4);
    check("a big jump up is immediate", stageFor(95, 0), 4);
    for (int current = unknown; current <= fullLevel; ++current)
        for (int percent = 1; percent <= 100; ++percent)
            if (stageFor(percent, current) < stageFor(percent - 1, current)) { ++failures; std::printf("FAIL  stages out of order\n"); }

    if (failures) std::printf("%d FAILED\n", failures);
    else std::printf("All battery checks passed\n");
    return failures != 0;
}
