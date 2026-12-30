// When each rep is announced, and that its tap and the longer buzzes never cut
// each other short. From firmware/vt-imp-dial:
//   g++ -std=gnu++17 -Wall -Wextra -Itools/host-checks/haptic-stub -I. tools/host-checks/rep_tap.cpp -o /tmp/tap && /tmp/tap
// The motor chip is a model; how the tap feels has to be checked on the dial.
#include <cstdio>
#include "ready_haptic.hpp"
#include "ready_set_review.hpp"

static int checks = 0, failures = 0;
#define CHECK(c, what) do { ++checks; if (!(c)) { ++failures; std::printf("FAIL line %d: %s (%s)\n", __LINE__, what, Wire.log.c_str()); } } while (0)

static void run(uint32_t until) { for (; Wire.now < until; Wire.now += 5) ready_haptic::serviceTap(Wire.now); }
static void clean() { Wire.now += 5000; Wire.log.clear(); ready_haptic::cancelTap(); }

int main() {
    ready_review::RepCalls calls;
    auto call = [&, last = 0u](uint32_t working, bool pending) mutable {
        const bool advance = working > last;
        last = working;
        return calls.update(working, pending, advance);
    };
    CHECK(!call(0, false), "quiet in warmups");
    CHECK(call(0, true) == 1, "rep 1 at the top");
    CHECK(!call(0, true) && !call(1, false), "not again when the trainer counts it");
    CHECK(call(1, true) == 2 && !call(1, false), "rep 2 at the top, then dropped");
    CHECK(call(1, true) == 2 && !call(2, false), "announced again on the next try");
    CHECK(call(3, false) == 3, "a rep that never showed as pending is announced when counted");
    CHECK(call(6, false) == 6 && !call(6, false), "one call for a batch");
    CHECK(!call(0, false) && call(0, true) == 1, "a new set starts over");

    clean();
    const uint32_t start = Wire.now;
    for (int rep = 0; rep < 6; ++rep) { ready_haptic::requestTap(Wire.now); run(start + 400 * (rep + 1)); }
    CHECK(Wire.log == "tttttt", "a clean tap on each fast rep");

    clean();
    ready_haptic::pulse(true); ready_haptic::requestTap(Wire.now); run(Wire.now + 1000);
    CHECK(Wire.log == "Bt", "a tap follows a reminder in the same pass");
    clean();
    ready_haptic::pulse(true); run(Wire.now + 100); ready_haptic::requestTap(Wire.now); run(Wire.now + 1000);
    CHECK(Wire.log == "Bt", "a tap follows a target cue already running");
    clean();
    ready_haptic::pulse(true, ready_haptic::alert750ms); ready_haptic::requestTap(Wire.now); run(Wire.now + 1500);
    CHECK(Wire.log == "L", "the warning is not cut short and no late tap follows");
    clean();
    ready_haptic::requestTap(Wire.now); run(Wire.now + 10); ready_haptic::pulse(true); run(Wire.now + 1000);
    CHECK(Wire.log == "t!B", "a longer buzz right after a tap plays in full");
    clean();
    ready_haptic::pulse(true); ready_haptic::requestTap(Wire.now); ready_haptic::cancelTap(); run(Wire.now + 1000);
    CHECK(Wire.log == "B", "no tap after the set ends");
    clean();
    ready_haptic::preview(true, ready_haptic::strongClick);
    CHECK(Wire.log == "t" && ready_haptic::lastResult() == ready_haptic::Result::Sent, "Test plays the tap");
    std::printf("%d checks, %d failed\n", checks, failures);
    return failures != 0;
}
