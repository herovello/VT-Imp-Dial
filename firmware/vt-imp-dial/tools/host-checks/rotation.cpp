// Screen rotation checks: the picture as the LCD controller places it on the
// glass, and touches on the glass, must agree at every rotation.
// Build and run from the sketch folder:
//   g++ -std=gnu++17 -O2 -Itools/host-checks -Itools/host-checks/arduino -I. tools/host-checks/rotation.cpp -o /tmp/rotation && /tmp/rotation
// The LCD side is a model of the controller's documented MADCTL bits and the
// values GFX Library 1.7.0 sends for the ST77916, not the physical dial.
// Pass a folder to also save each rotated Settings screen as PPM.
#include "host_stubs.hpp"
#include "ready_fault.hpp"
#include "ready_face.hpp"
#include "ready_menu.hpp"
#include "touch_retry.hpp"
#include <algorithm>
#include <cstdio>
#include <map>
#include <string>
using touch_retry::Kind;

static Arduino_GFX lcd;
static int failures = 0, checks = 0;
#define CHECK(cond, ...) do { ++checks; if (!(cond)) { ++failures; std::printf("FAIL line %d ", __LINE__); std::printf(__VA_ARGS__); std::printf("\n"); } } while (0)

struct Xy { int x, y; };
// Where a pixel of the picture lands on the glass.
static Xy onGlass(int turns, int x, int y) {
    constexpr int MY = 0x80, MX = 0x40, MV = 0x20;
    constexpr int madctl[] = {0, MX | MV, MX | MY, MY | MV};
    const int m = madctl[turns];
    if (m & MV) std::swap(x, y);
    if (m & MX) x = 359 - x;
    if (m & MY) y = 359 - y;
    return {x, y};
}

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
    for (int turns = 0; turns < 4; ++turns) {
        touch_retry::setRotation(turns);
        bool inverse = true;
        for (int y = 0; y < 360; ++y) for (int x = 0; x < 360; ++x) {
            const Xy g = onGlass(turns, x, y);
            const auto p = ready_rotation::toPicture(turns, g.x, g.y);
            inverse &= p.x == x && p.y == y;
        }
        CHECK(inverse, "touch map matches the picture at %d", turns);

        // Buttons are pressed where they are seen.
        const auto page = ready_face::Page::SettingEditor;
        auto tap = [&](int x, int y) {
            const Xy g = onGlass(turns, x, y);
            const auto e = stroke(g, g, 5);
            return e.kind == Kind::Tap ? ready_face::actionAt(e.x, e.y, page, {}, {}, {}) : ready_face::Action::None;
        };
        CHECK(tap(242, 262) == ready_face::Action::Apply, "Apply at %d", turns);
        CHECK(tap(118, 262) == ready_face::Action::Back, "Back at %d", turns);

        // Swipes follow the picture, by position and by the controller's own gesture code.
        const struct { Kind kind; int dx, dy; } swipes[] = {{Kind::Up, 0, -1}, {Kind::Down, 0, 1}, {Kind::Left, -1, 0}, {Kind::Right, 1, 0}};
        for (const auto& s : swipes) {
            const Xy a = onGlass(turns, 180 - 60 * s.dx, 180 - 60 * s.dy), b = onGlass(turns, 180 + 60 * s.dx, 180 + 60 * s.dy);
            CHECK(stroke(a, b, 0).kind == s.kind, "swipe %d at %d", int(s.kind), turns);
            const int code = b.y < a.y ? 1 : b.y > a.y ? 2 : b.x < a.x ? 3 : 4;
            CHECK(stroke(a, a, code).kind == s.kind, "gesture %d at %d", int(s.kind), turns);
            fakeMs += 1000; report(code, false, a);
            touch_retry::Event quick{};
            CHECK(touch_retry::nextEvent(quick) && quick.kind == s.kind, "quick gesture %d at %d", int(s.kind), turns);
        }
    }

    // Turning the picture under a finger must not press anything on release.
    touch_retry::setRotation(0);
    touch_retry::Event e{};
    fakeMs += 1000; report(0, true, {242, 262}); touch_retry::nextEvent(e);
    touch_retry::setRotation(1);
    fakeMs += 40; report(5, false, {242, 262});
    CHECK(!touch_retry::nextEvent(e), "touch across a rotation is dropped");

    // After a rotation the repaint covers the whole glass on every page.
    for (int p = 0; p <= int(ready_face::Page::Speaker); ++p) {
        ready_modes::View modes; ready_reps::View reps; ready_face::Extras ui;
        const uint32_t red[3] = {0x660000, 0x660000, 0x660000};
        ui.speakerStatus = "Off"; ui.editorTitle = "Screen rotation"; ui.editorValue = "Normal"; ui.editorHint = "";
        auto paint = [&](uint16_t old) {
            std::fill(lcd.fb, lcd.fb + 360 * 360, old);
            ready_face::begin(lcd);
            ready_face::draw(lcd, 40, ReadyLinkStatus::Connected, ready_face::Page(p), "Red", red, false, modes, nullptr, reps, 82, ui);
        };
        paint(0x1234);
        std::vector<uint16_t> first(lcd.fb, lcd.fb + 360 * 360);
        paint(0x4321);
        CHECK(!std::memcmp(first.data(), lcd.fb, first.size() * 2), "page %d leaves part of the old picture", p);
    }

    // The setting: starts Normal, wraps both ways, previews without saving, survives bad storage.
    ready_menu::Prefs prefs; Storage storage;
    prefs.load(storage);
    CHECK(prefs.rotation == 0, "starts Normal");
    ready_menu::Menu menu; menu.focus = ready_menu::Item::Rotation;
    menu.begin(prefs); menu.turn(-1);
    CHECK(menu.draft == 3 && prefs.rotation == 0, "turning previews only");
    menu.turn(1); menu.turn(1); menu.apply(prefs);
    CHECK(prefs.rotation == 1, "Apply keeps the rotation");
    storage.values["rotation"] = 2; prefs.load(storage); CHECK(prefs.rotation == 2, "rotation loads");
    storage.values["rotation"] = 9; prefs.load(storage); CHECK(prefs.rotation == 0, "bad value loads as Normal");

    if (argc > 1) for (int turns = 0; turns < 4; ++turns) {
        ready_face::Extras ui; ui.editorTitle = ready_menu::label(ready_menu::Item::Rotation);
        ui.editorValue = ready_rotation::name(turns); ui.editorHint = "Turn until this reads upright";
        const uint32_t blue[3] = {0x0055ff, 0x0055ff, 0x0055ff};
        ready_face::begin(lcd);
        ready_face::draw(lcd, 40, ReadyLinkStatus::Connected, ready_face::Page::SettingEditor, "Blue", blue, false, {}, nullptr, {}, 82, ui);
        std::vector<unsigned char> glass(360 * 360 * 3);
        for (int y = 0; y < 360; ++y) for (int x = 0; x < 360; ++x) {
            const Xy g = onGlass(turns, x, y); const uint16_t v = lcd.fb[y * 360 + x];
            unsigned char* out = &glass[(g.y * 360 + g.x) * 3];
            out[0] = (v >> 11) << 3; out[1] = ((v >> 5) & 63) << 2; out[2] = (v & 31) << 3;
        }
        FILE* f = std::fopen((std::string(argv[1]) + "/rotation-" + std::to_string(turns) + ".ppm").c_str(), "wb");
        std::fprintf(f, "P6 360 360 255\n"); std::fwrite(glass.data(), 1, glass.size(), f); std::fclose(f);
    }
    std::printf("%d checks, %d failed\n", checks, failures);
    return failures ? 1 : 0;
}
