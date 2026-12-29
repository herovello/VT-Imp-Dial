// The custom color chooser: its steps, saved form, touch areas and drawing.
// From firmware/vt-imp-dial:
//   g++ -std=gnu++17 -O1 -Wall -Wextra -Itools/host-checks -I. tools/host-checks/custom_color.cpp -o /tmp/custom && /tmp/custom
// Pass a folder to also write each screen there as a PPM.
#include "host_stubs.hpp"
#include "ready_fault.hpp"
#include "ready_face.hpp"
#include "ready_led_colors.hpp"
#include <cstdio>
#include <string>

using namespace custom_color;
using ready_face::Action;
using ready_face::Page;
static int checks = 0, failures = 0;
#define CHECK(c, what) do { ++checks; if (!(c)) { ++failures; std::printf("FAIL line %d: %s\n", __LINE__, what); } } while (0)

static Arduino_GFX lcd;
static std::string folder;

static void draw(const Editor& e, Page page = Page::CustomColor, const Choice* entry = nullptr, const char* feedback = nullptr) {
    ready_modes::View modes;
    ready_reps::View reps;
    ready_face::Extras ui;
    if (page == Page::CustomColor) ui.customEditor = &e;
    ui.customEntry = entry;
    const auto scheme = schemeAt(listIndex, entry ? *entry : e.draft);
    uint32_t visible[3];
    const bool any = led_presets::screenColors(scheme, visible) && (!entry || entry->set);
    ready_face::draw(lcd, 40, ReadyLinkStatus::Connected, page, "Custom", any ? visible : nullptr, false, modes, feedback, reps, 4, ui);
}
static void restart() { ready_face::begin(lcd); ready_face::lastModes = {}; ready_face::lastReps = {}; }
static void save(const char* name) {
    if (folder.empty()) return;
    FILE* f = std::fopen((folder + "/" + name + ".ppm").c_str(), "wb");
    if (!f) return;
    std::fprintf(f, "P6 360 360 255\n");
    for (uint16_t p : lcd.fb) {
        const unsigned char rgb[3] = {uint8_t((p >> 11) << 3), uint8_t(((p >> 5) & 63) << 2), uint8_t((p & 31) << 3)};
        std::fwrite(rgb, 1, 3, f);
    }
    std::fclose(f);
}
// What is on the glass after an update must equal a drawing from scratch.
static bool matchesFresh(const Editor& e, const char* feedback = nullptr) {
    static uint16_t shown[360 * 360];
    std::memcpy(shown, lcd.fb, sizeof(shown));
    restart();
    ready_tilt::markAll();
    draw(e, Page::CustomColor, nullptr, feedback);
    return !std::memcmp(shown, lcd.fb, sizeof(shown));
}
static Action hit(const Editor& e, int x, int y) {
    ready_face::Extras ui; ui.customEditor = &e;
    return ready_face::actionAt(x, y, Page::CustomColor, ready_modes::View{}, ready_reps::View{}, ui);
}

static void steps() {
    Editor e;
    e.begin({});
    CHECK(e.step == Step::Kind && !e.draft.rotating, "starts on steady");
    CHECK(!e.next() && e.step == Step::Color && !e.next() && e.step == Step::Shade && e.saves(), "steady: color, shade");
    e.turn(-1);
    CHECK(e.next(), "steady saves after its shade");

    e.begin({});
    e.turn(1);
    for (int i = 0; i < slots; ++i) {
        CHECK(!e.next() && e.step == Step::Color && e.slot == i, "rotating asks for each color");
        e.turn(i + 1);
        CHECK(!e.next() && e.step == Step::Shade && !e.saves(), "then its shade");
    }
    CHECK(!e.next() && e.step == Step::Preview && e.saves(), "then shows all three");
    CHECK(e.draft.picks[0].hue == 1 && e.draft.picks[1].hue == 14 && e.draft.picks[2].hue == 27, "each pick kept");
    e.change(1);
    CHECK(e.step == Step::Color && e.slot == 1, "tap a color to change it");
    e.turn(1); e.back();
    CHECK(e.step == Step::Preview && e.draft.picks[1].hue == 14, "Back leaves it alone");
    e.change(1); e.turn(1); e.next(); e.next();
    CHECK(e.step == Step::Preview && e.draft.picks[1].hue == 15, "changing one returns to the preview");
    int backs = 0;
    while (!e.back() && backs < 20) ++backs;
    CHECK(backs == 7, "Back walks through every step");
    CHECK(e.next() == false && e.slot == 0, "and starts over at the first color");

    e.begin({}); e.next();
    e.turn(-1); CHECK(e.pick().hue == hues - 1, "hue wraps");
    e.turn(1); CHECK(e.pick().hue == 0, "hue wraps back");
    e.next();
    for (int i = 0; i < 40; ++i) e.turn(1);
    CHECK(e.pick().shade == shades - 1 && color(e.pick()) == 0xffffffu, "pale end is white and stops");
    for (int i = 0; i < 40; ++i) e.turn(-1);
    CHECK(e.pick().shade == 0 && color(e.pick()) == 0x400000u, "dark end still lights");
    CHECK(color({0, fullShade}) == 0xff0000u && color({12, fullShade}) == 0x00ff00u && color({24, fullShade}) == 0x0000ffu, "full colors");
}

static void saved() {
    CHECK(!Choice::restore(0).set, "nothing saved");
    CHECK(!Choice::restore(0xffffffffu).set, "a damaged value is ignored");
    bool same = true;
    for (int h = 0; h < hues; ++h) for (int s = 0; s < shades; ++s) for (int r = 0; r < 2; ++r) {
        Choice c; c.set = true; c.rotating = r;
        c.picks[0] = {uint8_t(h), uint8_t(s)}; c.picks[1] = {uint8_t(hues - 1 - h), uint8_t(s)}; c.picks[2] = {uint8_t(h), uint8_t(shades - 1 - s)};
        same &= Choice::restore(c.packed()) == c;
    }
    CHECK(same, "every choice survives a restart");
    Choice c; c.set = true;
    auto s = schemeAt(listIndex, c);
    CHECK(s.rgb[0] == s.rgb[1] && s.rgb[1] == s.rgb[2] && !s.cycle, "steady is one color three times, sent once");
    s = schemeAt(listIndex, eagle());
    CHECK(s.rgb[0] == 0xff0000u && s.rgb[1] == 0xffffffu && s.rgb[2] == 0x0000ffu && s.brightness == 0.4f && !s.cycle, "American Eagle carries over");
    CHECK(Choice::restore(eagle().packed()) == eagle(), "and is saved");
    CHECK(!std::strcmp(schemeAt(0, c).name, led_presets::schemes[0].name), "the fixed colors are unchanged");
}

static void touch() {
    Editor e; e.begin({});
    CHECK(hit(e, 116, 167) == Action::CustomSteady && hit(e, 244, 167) == Action::CustomRotating, "the two cards");
    CHECK(hit(e, 118, 268) == Action::Back && hit(e, 242, 268) == Action::Apply, "Back and Next");
    e.next();
    CHECK(hit(e, 116, 167) == Action::None, "no cards on the color step");
    e.begin({}); e.turn(1); for (int i = 0; i < 7; ++i) e.next();
    CHECK(hit(e, 100, 160) == Action::CustomFirst && hit(e, 180, 160) == Action::CustomSecond && hit(e, 260, 160) == Action::CustomThird, "preview colors");
    ready_face::Extras ui; Choice c; ui.customEntry = &c;
    CHECK(ready_face::actionAt(180, 168, Page::LedPicker, {}, {}, ui) == Action::OpenCustom, "tap the name to change it");
    CHECK(ready_face::actionAt(180, 168, Page::LedPicker, {}, {}, {}) == Action::None, "only on Custom");
}

static void drawing(bool heads) {
    ready_modes::setFiendishTheme(heads);
    const std::string prefix = heads ? "heads-" : "";
    const auto shot = [&](const char* name) { save((prefix + name).c_str()); };
    Choice c;
    Editor e;
    restart(); draw(e, Page::LedPicker, &c); shot("0-list-new");
    e.begin(c);
    draw(e); shot("1-steady"); CHECK(matchesFresh(e), "opening the chooser");
    e.turn(1); draw(e); shot("2-rotating"); CHECK(matchesFresh(e), "the other card");
    long most = 0;
    for (int i = 0; i < slots; ++i) {
        e.next(); draw(e); CHECK(matchesFresh(e), "color step");
        bool same = true;
        for (int n = 0; n < hues; ++n) {
            e.turn(1); lcd.resetStats(); draw(e); most = std::max(most, lcd.pixelsWritten);
            same &= matchesFresh(e);
        }
        CHECK(same, "turning around the rainbow leaves nothing behind");
        shot(i ? "4-color" : "3-color");
        e.next(); draw(e); CHECK(matchesFresh(e), "shade step");
        same = true;
        for (int n = 0; n < shades; ++n) { e.turn(n < 10 ? -1 : 1); lcd.resetStats(); draw(e); most = std::max(most, lcd.pixelsWritten); same &= matchesFresh(e); }
        CHECK(same, "turning through the shades leaves nothing behind");
        shot(i ? "6-shade" : "5-shade");
        while (e.pick().shade != fullShade) e.turn(-1);
    }
    CHECK(most < 20000, "a turn redraws a small part of the screen");
    std::printf("a turn sends at most %ld of 129600 pixels\n", most);
    e.next();
    for (int i = 0; i < slots; ++i) { e.playing = i; draw(e); CHECK(matchesFresh(e), "preview"); }
    shot("7-preview");
    draw(e, Page::CustomColor, nullptr, "Not saved"); shot("8-not-saved"); CHECK(matchesFresh(e, "Not saved"), "a save error appears");
    draw(e); CHECK(matchesFresh(e), "and clears");
    c = e.draft; c.set = true;
    draw(e, Page::LedPicker, &c); shot("9-list-saved");
    static uint16_t shown[360 * 360]; std::memcpy(shown, lcd.fb, sizeof(shown));
    restart(); draw(e, Page::LedPicker, &c); CHECK(!std::memcmp(shown, lcd.fb, sizeof(shown)), "back to the list");
    c.rotating = false; draw(e, Page::LedPicker, &c); shot("9-list-steady");
    draw(e, Page::Ready); shot("ready");
    std::memcpy(shown, lcd.fb, sizeof(shown));
    restart(); draw(e, Page::Ready); CHECK(!std::memcmp(shown, lcd.fb, sizeof(shown)), "nothing left on Ready");
    e.begin({}); e.next(); draw(e); shot("steady-color");
    e.next(); draw(e); shot("steady-shade");
    draw(e, Page::CustomColor, nullptr, "Not saved"); shot("steady-not-saved");
    ready_modes::setFiendishTheme(false);
}

// On a tilted screen, the ring and marker sit where turning the picture puts them.
static void tilted() {
    for (int tilt = -3; tilt <= 3; ++tilt) {
        ready_tilt::begin(tilt);
        Editor e; e.begin({}); e.draft.rotating = true;
        restart(); draw(e);
        const auto check = [&](const char* what) {
            draw(e);
            CHECK(matchesFresh(e), what);
            int wrong = 0;
            const auto p = custom_face::at(custom_face::markerDegrees(e) + tilt * 15, custom_face::ringMiddle);
            const bool ring = e.step == Step::Color || e.step == Step::Shade;
            if (ring) wrong += lcd.fb[int(p.y + 0.5f) * 360 + int(p.x + 0.5f)] != ready_face::rgb565(color(e.pick()));
            for (int d = 0; d < 360; d += 3) {
                const auto g = custom_face::at(d + 0.5f + tilt * 15, e.step == Step::Kind ? 164.f : custom_face::ringMiddle);
                if (ring && std::hypot(g.x - p.x, g.y - p.y) < 20) continue;
                if (e.step == Step::Shade && (d < 150 || d > 210) && (d > 138 && d < 222)) continue;  // Round ends.
                if (e.step == Step::Kind && (d % 60 < 3 || d % 60 > 56)) continue;
                const uint16_t seen = lcd.fb[int(g.y + 0.5f) * 360 + int(g.x + 0.5f)], want = custom_face::scene.colors[d];
                wrong += std::abs((seen >> 11) - (want >> 11)) > 2 || std::abs((seen >> 5 & 63) - (want >> 5 & 63)) > 4 || std::abs((seen & 31) - (want & 31)) > 2;
            }
            if (wrong) std::printf("tilt %d: %d wrong\n", tilt * 15, wrong);
            CHECK(!wrong, what);
        };
        check("tilted cards");
        long most = 0;
        for (int i = 0; i < slots; ++i) {
            e.next(); check("tilted color");
            for (int n = 0; n < hues; ++n) { e.turn(1); lcd.resetStats(); draw(e); most = std::max(most, lcd.pixelsWritten); if (n % 5 == 0) check("tilted rainbow"); }
            e.next(); check("tilted shade");
            for (int n = 0; n < 12; ++n) { e.turn(n < 6 ? -1 : 1); check("tilted shades"); }
        }
        if (tilt == 1) save("tilt-shade");
        e.next();
        for (int i = 0; i < slots; ++i) { e.playing = i; check("tilted preview"); }
        // In and out of a set, whose ring is drawn straight onto the glass.
        ready_modes::View modes; modes.restore(ready_modes::kModeFormat | ready_modes::kDefaultMask);
        modes.firstLoadCheck = false;
        ready_reps::View reps; reps.source = ready_reps::Source::Trainer; reps.phase = ready_reps::Phase::Active;
        reps.warmupTarget = reps.warmup = 3; reps.working = 2; reps.insight.romPermille = 500;
        const uint32_t red[3] = {0x660000, 0x660000, 0x660000};
        ready_face::draw(lcd, 40, ReadyLinkStatus::Connected, Page::Ready, "Red", red, false, modes, nullptr, reps, 4, {});
        if (tilt == 1) save("tilt-set");
        check("tilted chooser after a set");
        Choice c = e.draft; c.set = true;
        draw(e, Page::LedPicker, &c); if (tilt == 1) save("tilt-list");
        draw(e, Page::Ready); if (tilt == 1) save("tilt-ready");
        std::printf("tilt %d: a turn sends at most %ld pixels\n", tilt * 15, most);
    }
    ready_tilt::begin(0);
}

int main(int argc, char** argv) {
    if (argc > 1) folder = argv[1];
    steps(); saved(); touch(); drawing(false); drawing(true); tilted();
    std::printf("%d checks, %d failed\n", checks, failures);
    return failures != 0;
}
