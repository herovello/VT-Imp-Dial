// Pixels sent to the panel per update during a set: same scenario against RC36 and RC37 sources.
#include "host_stubs.hpp"
#include "ready_fault.hpp"
#include "ready_face.hpp"
#include <cstdio>
static Arduino_GFX lcd;
int main(int argc, char**) {
    for (int variations = 1; variations >= 0; --variations) {
        ready_modes::View m;
        m.restore(ready_modes::kModeFormat | ready_modes::kDefaultMask | (5 << 6));
        m.firstLoadCheck = false; m.showComplications = variations; m.setPerRepKg(2);
        ready_reps::View r; r.source = ready_reps::Source::Trainer; r.phase = ready_reps::Phase::Active; r.warmupTarget = 3;
        static const uint32_t red[3] = {0x660000, 0x660000, 0x660000};
        ready_face::Extras ui;
        ready_face::begin(lcd); lcd.resetStats();
        ready_face::draw(lcd, 40, ReadyLinkStatus::Connected, ready_face::Page::Ready, "Red", red, false, m, nullptr, r, 82, ui);
        long total = 0;
        std::printf("variations %s: start %ld", variations ? "on" : "off", lcd.pixelsWritten);
        for (int step = 1; step <= 6; ++step) {
            if (step <= 3) r.warmup = step; else { r.working = step - 3; r.load.currentTenthsLb = 400 + step; r.insight.romPermille = 700; r.insight.tickPermille = 900; }
            lcd.resetStats();
            ready_face::draw(lcd, 40, ReadyLinkStatus::Connected, ready_face::Page::Ready, "Red", red, false, m, nullptr, r, 82, ui);
            std::printf(" | %s%d %ld", step <= 3 ? "w" : "r", step <= 3 ? step : step - 3, lcd.pixelsWritten);
            total += lcd.pixelsWritten;
        }
        std::printf(" | total %ld\n", total);
    }
}
