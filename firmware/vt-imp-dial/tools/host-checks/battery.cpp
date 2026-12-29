// Host check for the learned battery scale. From the firmware folder:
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
static int run(ready_battery::Reader& b, unsigned railMv, uint32_t seconds) {
    hostPinMv = railMv / 2;
    int last = 0;
    while (seconds--) { now += 1000; last = b.poll(now); }
    return last;
}
static int boltNumber(const ready_battery::Reader& b) {
    return ready_battery::chargingPercent(b.shown(ready_battery::alternateMs));
}

int main() {
    using namespace ready_battery;
    constexpr uint32_t hour = 3600;
    {
        Reader b;
        check("uncalibrated 4092 mV", run(b, 4092, 30), 89);
        run(b, 5000, 7 * hour);
        check("bolt number after 7 h on USB", boltNumber(b), 89);
        run(b, 5000, 2 * hour);
        check("bolt number after 9 h on USB", boltNumber(b), 100);
        check("just unplugged", run(b, 4092, 5), 100);
        check("two minutes later", run(b, 4092, 120), 100);
        check("learned full mV", b.fullMilliVolts(), 4092);
        check("4000 mV", run(b, 4000, 60), 88);
        check("3700 mV", run(b, 3700, 60), 39);
        check("3300 mV", run(b, 3300, 60), 0);
        run(b, 5000, hour);
        run(b, 3800, 120);
        check("short charge leaves the calibration alone", b.fullMilliVolts(), 4092);
        Reader restarted;
        restarted.restoreFull(b.fullMilliVolts());
        check("kept after a restart", run(restarted, 4092, 30), 100);
        run(b, 5000, 9 * hour);
        run(b, 4150, 120);
        check("a later overnight charge relearns upward", b.fullMilliVolts(), 4150);
    }
    {
        Reader b;
        run(b, 3900, 30);
        run(b, 5000, 9 * hour);
        check("weak cell shows its real reading", run(b, 3900, 120), 65);
        check("weak cell is not learned", b.fullMilliVolts(), nominalFullMv);
        b.restoreFull(0); b.restoreFull(5000);
        check("bad saved values ignored", b.fullMilliVolts(), nominalFullMv);
    }
    {
        Reader b;
        run(b, 5000, 9 * hour);
        check("no battery reading yet: bolt alone", boltNumber(b), 101);
        run(b, 4092, 30);
        run(b, 5000, 60);  // Plugged back in before it settled.
        run(b, 4092, 120);
        check("replugged early: nothing learned", b.fullMilliVolts(), nominalFullMv);
    }
    {
        now = 0xFFFFFFFFu - 4 * hour * 1000;
        Reader b;
        run(b, 4092, 30);
        run(b, 5000, 9 * hour);
        run(b, 4092, 120);
        check("clock rollover during the charge", b.fullMilliVolts(), 4092);
    }
    std::printf(failures ? "%d FAILED\n" : "All battery checks passed\n", failures);
    return failures != 0;
}
