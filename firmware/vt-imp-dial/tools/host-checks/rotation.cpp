// Screen rotation checks: the picture as the LCD controller places it on the
// glass, and touches on the glass, must agree at every rotation.
// Build and run from the sketch folder:
//   g++ -std=gnu++17 -O2 -Itools/host-checks -Itools/host-checks/arduino -I. tools/host-checks/rotation.cpp -o /tmp/rotation && /tmp/rotation
// The LCD side is a model of the controller's documented MADCTL bits and the
// values GFX Library 1.7.0 sends for the ST77916, not the physical dial.
// Set timings printed here are for this computer; on the dial use Watch Dial Speed.command.
// Pass a folder to also save each rotated Settings screen as PPM.
#include "host_stubs.hpp"
#include "ready_fault.hpp"
#include "ready_face.hpp"
#include "ready_menu.hpp"
#include "touch_retry.hpp"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <map>
#include <string>
using touch_retry::Kind;

static Arduino_GFX lcd;
static int failures = 0, checks = 0;
#define CHECK(cond, ...) do { ++checks; if (!(cond)) { ++failures; std::printf("FAIL line %d ", __LINE__); std::printf(__VA_ARGS__); std::printf("\n"); } } while (0)

struct Xy { int x, y; };
// Where a pixel sent to the controller lands on the glass.
static Xy fromController(int turns, int x, int y) {
    constexpr int MY = 0x80, MX = 0x40, MV = 0x20;
    constexpr int madctl[] = {0, MX | MV, MX | MY, MY | MV};
    const int m = madctl[turns];
    if (m & MV) std::swap(x, y);
    if (m & MX) x = 359 - x;
    if (m & MY) y = 359 - y;
    return {x, y};
}

// The glass as the user sees it, native upright.
static std::vector<uint16_t> glass(int step) {
    std::vector<uint16_t> out(360 * 360);
    for (int y = 0; y < 360; ++y) for (int x = 0; x < 360; ++x) {
        const Xy g = fromController(ready_rotation::quarter(step), x, y);
        out[g.y * 360 + g.x] = lcd.fb[y * 360 + x];
    }
    return out;
}
// Ideal position of a picture point on the glass, from plain trigonometry.
static Xy onGlass(int step, int x, int y) {
    const double a = step * M_PI / 12, dx = x - 179.5, dy = y - 179.5;
    return {int(std::lround(179.5 + dx * std::cos(a) - dy * std::sin(a))), int(std::lround(179.5 + dx * std::sin(a) + dy * std::cos(a)))};
}
static bool onRoundGlass(int x, int y) { return std::hypot(x - 179.5, y - 179.5) < 180; }
static uint16_t buffer[ready_face::transferCapacity];

static void report(int gesture, bool down, Xy p) {
    Wire.registers[0] = gesture; Wire.registers[1] = down;
    Wire.registers[2] = (down ? 0x80 : 0x40) | (p.x >> 8); Wire.registers[3] = p.x;
    Wire.registers[4] = p.y >> 8; Wire.registers[5] = p.y;
    fakeIrq();
}
static touch_retry::Event stroke(Xy from, Xy to, int gesture) {
    touch_retry::Event e{};
    fakeMs += 1000;
    report(0, true, from); touch_retry::nextEvent(e);
    fakeMs += 40; report(0, true, to); touch_retry::nextEvent(e);
    fakeMs += 40; report(gesture, false, to);
    return touch_retry::nextEvent(e) ? e : touch_retry::Event{};
}

struct Storage {
    std::map<std::string, int> values;
    int getInt(const char* k, int d) { return values.count(k) ? values[k] : d; }
    bool getBool(const char* k, bool d) { return getInt(k, d); }
};

int main(int argc, char** argv) {
    touch_retry::begin();
    for (int step = 0; step < ready_rotation::steps; ++step) {
        CHECK(ready_rotation::quarter(step) * 90 + ready_rotation::tilt(step) * 15 == (step >= 21 ? step * 15 - 360 : step * 15),
              "quarter and tilt add up at %d", step * 15);
        touch_retry::setRotation(step);
        ready_tilt::begin(ready_rotation::tilt(step));
        // Every touch on the glass maps to the picture point under it.
        int worst = 0;
        for (int y = 0; y < 360; ++y) for (int x = 0; x < 360; ++x) {
            const Xy g = onGlass(step, x, y);
            if (!onRoundGlass(g.x, g.y) || !onRoundGlass(x, y)) continue;
            const auto p = ready_rotation::toPicture(step, g.x, g.y);
            worst = std::max({worst, std::abs(p.x - x), std::abs(p.y - y)});
        }
        CHECK(worst <= (ready_rotation::tilt(step) ? 1 : 0), "touch map is within a pixel at %d (%d)", step * 15, worst);

        // A mark drawn on the picture shows up on the glass where touch expects it.
        for (const Xy mark : {Xy{242, 262}, Xy{118, 262}, Xy{180, 40}}) {
            std::vector<uint16_t> black(360 * 360), white(81, 0xffff);
            ready_tilt::write(lcd, 0, 0, black.data(), 360, 360);
            ready_tilt::write(lcd, mark.x - 4, mark.y - 4, white.data(), 9, 9);
            ready_tilt::flush(lcd, buffer, ready_face::transferCapacity);
            const auto seen = glass(step);
            double sx = 0, sy = 0, n = 0;
            for (int y = 0; y < 360; ++y) for (int x = 0; x < 360; ++x)
                if (onRoundGlass(x, y)) { const int v = seen[y * 360 + x] >> 11; sx += v * x; sy += v * y; n += v; }
            const Xy want = onGlass(step, mark.x, mark.y);
            CHECK(n && std::abs(sx / n - want.x) < 1 && std::abs(sy / n - want.y) < 1, "mark at %d,%d on the glass at %d", mark.x, mark.y, step * 15);
        }

        // Buttons are pressed where they are seen.
        const auto page = ready_face::Page::SettingEditor;
        auto tap = [&](int x, int y) {
            const Xy g = onGlass(step, x, y);
            const auto e = stroke(g, g, 5);
            return e.kind == Kind::Tap ? ready_face::actionAt(e.x, e.y, page, {}, {}, {}) : ready_face::Action::None;
        };
        CHECK(tap(242, 262) == ready_face::Action::Apply, "Apply at %d", step * 15);
        CHECK(tap(118, 262) == ready_face::Action::Back, "Back at %d", step * 15);

        // Swipes follow the picture, by position and by the controller's own gesture code.
        const bool diagonal = std::abs(ready_rotation::tilt(step)) == 3;
        const struct { Kind kind; int dx, dy; } swipes[] = {{Kind::Up, 0, -1}, {Kind::Down, 0, 1}, {Kind::Left, -1, 0}, {Kind::Right, 1, 0}};
        for (const auto& s : swipes) {
            const Xy a = onGlass(step, 180 - 60 * s.dx, 180 - 60 * s.dy), b = onGlass(step, 180 + 60 * s.dx, 180 + 60 * s.dy);
            const int dx = b.x - a.x, dy = b.y - a.y;
            const int code = std::abs(dy) > std::abs(dx) ? (dy < 0 ? 1 : 2) : (dx < 0 ? 3 : 4);
            CHECK(stroke(a, b, 0).kind == s.kind, "swipe %d at %d", int(s.kind), step * 15);
            CHECK(stroke(a, b, code).kind == s.kind, "swipe %d with gesture code at %d", int(s.kind), step * 15);
            // With no movement seen, a 45 degree swipe is dropped rather than guessed.
            CHECK(stroke(a, a, code).kind == (diagonal ? Kind::None : s.kind), "gesture %d at %d", int(s.kind), step * 15);
            fakeMs += 1000; report(code, false, a);
            touch_retry::Event quick{};
            CHECK(touch_retry::nextEvent(quick) == !diagonal && (diagonal || quick.kind == s.kind), "quick gesture %d at %d", int(s.kind), step * 15);
        }
    }
    ready_tilt::begin(0);

    // Turning the picture under a finger must not press anything on release.
    touch_retry::setRotation(0);
    touch_retry::Event e{};
    fakeMs += 1000; report(0, true, {242, 262}); touch_retry::nextEvent(e);
    touch_retry::setRotation(1);
    fakeMs += 40; report(5, false, {242, 262});
    CHECK(!touch_retry::nextEvent(e), "touch across a rotation is dropped");

    // After a rotation the repaint covers the whole glass on every page.
    for (int p = 0; p <= int(ready_face::Page::CustomColor); ++p) {
        ready_modes::View modes; ready_reps::View reps; ready_face::Extras ui;
        const custom_color::Editor editor; ui.customEditor = &editor;
        modes.draft = p == int(ready_face::Page::EccentricEditor) ? 100 : 0;
        const uint32_t red[3] = {0x660000, 0x660000, 0x660000};
        ui.speakerStatus = "Off"; ui.editorTitle = "Screen rotation"; ui.editorValue = "Normal"; ui.editorHint = "";
        auto paint = [&](uint16_t old) {
            std::fill(lcd.fb, lcd.fb + 360 * 360, old);
            ready_face::begin(lcd);
            ready_face::draw(lcd, 40, ReadyLinkStatus::Connected, ready_face::Page(p), "Red", red, false, modes, nullptr, reps, 4, ui);
        };
        paint(0x1234);
        std::vector<uint16_t> first(lcd.fb, lcd.fb + 360 * 360);
        paint(0x4321);
        CHECK(!std::memcmp(first.data(), lcd.fb, first.size() * 2), "page %d leaves part of the old picture", p);
    }

    // Partial updates during a set leave exactly what a full redraw would, and
    // the cost of each kind of update (this computer's time, for comparison only).
    for (int tilt = -3; tilt <= 3; ++tilt) {
        ready_tilt::begin(tilt);
        ready_modes::View modes; modes.restore(ready_modes::kModeFormat | ready_modes::kDefaultMask | (ready_modes::kTut << 6));
        modes.firstLoadCheck = false;
        ready_reps::View reps; ready_face::Extras ui;
        reps.source = ready_reps::Source::Trainer; reps.phase = ready_reps::Phase::Active;
        reps.warmupTarget = 3; reps.warmup = 3; reps.working = 1; reps.load.currentTenthsLb = 400;
        reps.insight.romPermille = 100; reps.insight.leftBar = 10; reps.insight.rightBar = 10;
        const uint32_t red[3] = {0x660000, 0x660000, 0x660000};
        const auto draw = [&] {
            lcd.resetStats();
            const auto t = std::chrono::steady_clock::now();
            ready_face::draw(lcd, 40, ReadyLinkStatus::Connected, ready_face::Page::Ready, "Red", red, false, modes, nullptr, reps, 4, ui);
            return std::pair<long, double>(lcd.pixelsWritten, std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - t).count());
        };
        ready_face::begin(lcd);
        const auto full = draw();
        // Each part of the tilted face against plain trigonometry: the ring must
        // sit on the glass exactly where turning the picture would put it.
        if (tilt) {
            int wrong = 0;
            for (int g = 0; g < 720; g += 5) {
                const double a = (g + 0.5) * M_PI / 360, picture = a - tilt * M_PI / 12;
                const int x = std::lround(179.5 + 163.75 * std::sin(a)), y = std::lround(179.5 - 163.75 * std::cos(a));
                const int step = (int(std::floor(picture * 360 / M_PI)) + 1440) % 720;
                if (std::min(std::abs(step - ready_face::arc.lit), 720 - step) < 3 || std::abs(step - ready_face::arc.tick) < 5) continue;
                const uint16_t want = step < ready_face::arc.lit ? ready_face::arcLitInk.shades[15] : ready_face::arcTrackInk.shades[15];
                wrong += lcd.fb[y * 360 + x] != want;
            }
            CHECK(!wrong, "ring turns with the picture at tilt %d (%d wrong)", tilt * 15, wrong);
        }
        long most = 0, sum = 0; double time = 0; int n = 0; bool same = true;
        for (int i = 1; i <= 60; ++i) {
            reps.insight.romPermille = 100 + i * 14; reps.insight.leftBar = i % 20; reps.insight.rightBar = (i * 7) % 20;
            reps.load.currentTenthsLb += 7;
            if (i % 20 == 0) ++reps.working;
            ui.targetCue = i % 20 < 5;
            reps.pendingRep = i % 20 > 14; reps.insight.tickPermille = i < 30 ? 700 : 760; reps.insight.slowing = i > 50;
            const auto cost = draw();
            most = std::max(most, cost.first); sum += cost.first; time += cost.second; ++n;
            if (!tilt || i % 5) continue;
            std::vector<uint16_t> partial(lcd.fb, lcd.fb + 360 * 360);
            ready_tilt::markAll(); ready_tilt::flush(lcd, buffer, ready_face::transferCapacity);
            for (int y = 0; y < 360; ++y) for (int x = 0; x < 360; ++x)
                if (onRoundGlass(x, y)) same &= partial[y * 360 + x] == lcd.fb[y * 360 + x];
        }
        CHECK(same, "partial set updates match a full redraw at tilt %d", tilt * 15);
        std::printf("tilt %3d: full %6ld px %5.0f us | set update avg %6ld px %5.0f us, most %6ld px\n", tilt * 15, full.first, full.second, sum / n, time / n, most);
    }
    ready_tilt::begin(0);

    // V1.1: a counted rep changes the number and nothing on the ring, and the
    // TUT target cue changes only its own line. Each frame must match a redraw.
    for (int mode : {ready_modes::kOldSchool, ready_modes::kTut}) for (int tilt : {0, 1, -3}) {
        ready_tilt::begin(tilt);
        ready_modes::View modes; modes.restore(ready_modes::kModeFormat | ready_modes::kDefaultMask | (mode << 6));
        modes.firstLoadCheck = false;
        ready_reps::View reps; ready_face::Extras ui;
        reps.source = ready_reps::Source::Trainer; reps.phase = ready_reps::Phase::Active;
        reps.status = ready_reps::Status::Receiving; reps.warmupTarget = reps.warmup = 3; reps.working = 1;
        reps.load.currentTenthsLb = 400; reps.load.currentTenthsKg = 181;
        reps.insight.romPermille = 400; reps.insight.tickPermille = 900;
        const uint32_t red[3] = {0x660000, 0x660000, 0x660000};
        const auto draw = [&] {
            ready_face::draw(lcd, 40, ReadyLinkStatus::Connected, ready_face::Page::Ready, "Red", red, false, modes, nullptr, reps, 4, ui);
            return std::vector<uint16_t>(lcd.fb, lcd.fb + 360 * 360);
        };
        const auto fresh = [&] {
            ready_face::begin(lcd); ready_face::lastModes = {}; ready_face::lastReps = {};
            ready_tilt::markAll();
            return draw();
        };
        const auto ringSame = [&](const std::vector<uint16_t>& a, const std::vector<uint16_t>& b) {
            for (int i = 0; i < 360 * 360; ++i)
                if (std::hypot(i % 360 - 179.5, i / 360 - 179.5) > 158 && onRoundGlass(i % 360, i / 360) && a[i] != b[i]) return false;
            return true;
        };
        auto shown = fresh();
        for (int rep = 2; rep <= 4; ++rep) {
            const auto step = [&](const char* what) {
                lcd.resetStats();
                const auto next = draw();
                const long sent = lcd.pixelsWritten;
                CHECK(ringSame(shown, next), "%s leaves the ring alone (mode %d tilt %d)", what, mode, tilt * 15);
                CHECK(next == fresh(), "%s matches a full redraw (mode %d tilt %d)", what, mode, tilt * 15);
                CHECK(sent < 30000, "%s sends %ld pixels (mode %d tilt %d)", what, sent, mode, tilt * 15);
                shown = next;
            };
            reps.pendingRep = true; step("the number at the top");
            const auto atTop = shown;
            if (mode == ready_modes::kTut) { ui.targetCue = true; step("the target cue"); }
            reps.pendingRep = false; reps.working = rep; step("the counted rep");
            if (mode == ready_modes::kOldSchool) CHECK(shown == atTop, "the count changes nothing on screen (tilt %d)", tilt * 15);
            if (mode == ready_modes::kTut) { ui.targetCue = false; step("the cue ending"); }
        }
        ui.repCue = true;
        CHECK(!ringSame(shown, draw()), "the rep reminder still lights the ring");
    }
    ready_tilt::begin(0);

    // The setting: starts Normal, wraps both ways, previews without saving, survives bad storage.
    ready_menu::Prefs prefs; Storage storage;
    prefs.load(storage);
    CHECK(prefs.rotation == 0, "starts Normal");
    ready_menu::Menu menu; menu.focus = ready_menu::Item::Rotation;
    menu.begin(prefs); menu.turn(-1);
    CHECK(menu.draft == 23 && prefs.rotation == 0, "turning previews only");
    menu.turn(1); menu.turn(1); menu.apply(prefs);
    CHECK(prefs.rotation == 1, "Apply keeps the rotation");
    storage.values["rotation"] = 3; prefs.load(storage); CHECK(prefs.rotation == 18, "V1.1's Turned left carries over");
    storage.values["rotation"] = 9; prefs.load(storage); CHECK(prefs.rotation == 0, "bad V1.1 value loads as Normal");
    storage.values["rotation-15"] = 7; prefs.load(storage); CHECK(prefs.rotation == 7, "15 degree step loads");
    storage.values["rotation-15"] = 24; prefs.load(storage); CHECK(prefs.rotation == 0, "bad value loads as Normal");

    if (argc > 1) for (int step = 0; step < ready_rotation::steps; ++step) for (int page = 0; page < 2; ++page) {
        ready_tilt::begin(ready_rotation::tilt(step));
        char degrees[8]; std::snprintf(degrees, sizeof(degrees), "%d", ready_rotation::angle(step));
        ready_face::Extras ui; ui.editorTitle = ready_menu::label(ready_menu::Item::Rotation);
        ui.editorValue = degrees; ui.editorHint = "Degrees · turn until upright";
        ready_modes::View modes; modes.restore(ready_modes::kModeFormat | ready_modes::kDefaultMask); modes.firstLoadCheck = false;
        const uint32_t blue[3] = {0x0055ff, 0x0055ff, 0x0055ff};
        ready_face::begin(lcd);
        ready_face::draw(lcd, 40, ReadyLinkStatus::Connected, page ? ready_face::Page::Ready : ready_face::Page::SettingEditor,
                         "Blue", blue, false, modes, nullptr, {}, 4, ui);
        const auto seen = glass(step);
        std::vector<unsigned char> rgb;
        for (int i = 0; i < 360 * 360; ++i) {
            const uint16_t v = onRoundGlass(i % 360, i / 360) ? seen[i] : 0x4208;
            rgb.insert(rgb.end(), {uint8_t((v >> 11) << 3), uint8_t(((v >> 5) & 63) << 2), uint8_t((v & 31) << 3)});
        }
        FILE* f = std::fopen((std::string(argv[1]) + (page ? "/ready-" : "/rotation-") + std::to_string(step * 15) + ".ppm").c_str(), "wb");
        std::fprintf(f, "P6 360 360 255\n"); std::fwrite(rgb.data(), 1, rgb.size(), f); std::fclose(f);
    }
    std::printf("%d checks, %d failed\n", checks, failures);
    return failures ? 1 : 0;
}
