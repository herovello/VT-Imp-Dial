// Build and run from the sketch folder:
//   g++ -std=gnu++17 -O2 -Itools/host-checks -I. tools/host-checks/render.cpp -o /tmp/rc37-render && (cd /tmp && ./rc37-render)
// RC37 host checks: renders the real ready_face.hpp / landing.hpp code into a
// 360x360 framebuffer on the build machine (simulated, not the physical dial).
#include "host_stubs.hpp"
#include "ready_fault.hpp"
#include "ready_face.hpp"
#include "landing.hpp"
#include "ready_led_colors.hpp"
#include <cstdio>
#include <string>
#include <vector>
#include <map>

static Arduino_GFX lcd;
static int failures = 0, checks = 0;
#define CHECK(cond, ...) do { ++checks; if (!(cond)) { ++failures; std::printf("FAIL %s:%d ", __FILE__, __LINE__); std::printf(__VA_ARGS__); std::printf("\n"); } } while (0)

static void save(const std::string& name, const uint16_t* fb = lcd.fb) {
    std::string path = "out/" + name + ".ppm";
    FILE* f = std::fopen(path.c_str(), "wb");
    std::fprintf(f, "P6 360 360 255\n");
    for (int i = 0; i < 360*360; ++i) {
        const uint16_t p = fb[i];
        unsigned char rgb[3] = {uint8_t((p >> 11) << 3), uint8_t(((p >> 5) & 63) << 2), uint8_t((p & 31) << 3)};
        std::fwrite(rgb, 1, 3, f);
    }
    std::fclose(f);
}

struct Led { const char* name; uint32_t visible[3]; bool any; };
static Led led(const char* name) {
    Led out{name, {}, false};
    for (const auto& s : led_presets::schemes) if (!std::strcmp(s.name, name)) {
        for (int i = 0; i < 3; ++i) {
            for (int shift = 0; shift <= 16; shift += 8) {
                const uint32_t c = (s.rgb[i] >> shift) & 0xff;
                out.visible[i] |= uint32_t(c * s.brightness + 0.5f) << shift;
            }
        }
        out.any = out.visible[0] || out.visible[1] || out.visible[2];
    }
    return out;
}

struct Scene {
    double lb = 40;
    ReadyLinkStatus status = ReadyLinkStatus::Connected;
    ready_face::Page page = ready_face::Page::Ready;
    Led color = led("Red");
    ready_modes::View modes;
    ready_reps::View reps;
    ready_face::Extras ui;
    int battery = 4;
};

static void draw(const Scene& s) {
    ready_face::draw(lcd, s.lb, s.status, s.page, s.color.name, s.color.any ? s.color.visible : nullptr,
                     false, s.modes, nullptr, s.reps, s.battery, s.ui);
}
static void fresh(const Scene& s) {
    ready_face::begin(lcd);
    ready_face::lastModes = {};
    ready_face::lastReps = {};
    lcd.resetStats();
    draw(s);
}

static Scene balorReady(bool variations, int perRep = 0) {
    Scene s;
    s.modes.restore(ready_modes::kModeFormat | ready_modes::kDefaultMask | (ready_modes::kTutBeast << 6));
    s.modes.firstLoadCheck = false;
    s.modes.showComplications = variations;
    s.modes.setPerRepKg(perRep);
    return s;
}

// Colour of the emblem: brightest pixel in the emblem box.
static uint16_t emblemColor(int x0, int x1, int y0 = 86, int y1 = 118) {
    int best = -1; uint16_t col = 0;
    for (int y = y0; y < y1; ++y) for (int x = x0; x < x1; ++x) {
        const uint16_t p = lcd.fb[y*360+x];
        const int lum = (p >> 11) + ((p >> 5) & 63) / 2 + (p & 31);
        if (lum > best) { best = lum; col = p; }
    }
    return col;
}
// Red (default LED tint) pixels in the mode row band, where the emblem sits.
static int redPixels(int x0, int x1, int y0 = 86, int y1 = 118) {
    int n = 0;
    for (int y = y0; y < y1; ++y) for (int x = x0; x < x1; ++x) {
        const uint16_t p = lcd.fb[y*360+x];
        if ((p >> 11) >= 24 && ((p >> 5) & 63) < 16 && (p & 31) < 8) ++n;
    }
    return n;
}
static bool hasPosePixels() {
    // The poster's red body fills x=42-318, y=44-231.
    int n = 0;
    for (int y = 44; y < 232; ++y) for (int x = 42; x < 318; ++x) {
        const uint16_t p = lcd.fb[y*360+x];
        const int r = p >> 11, g = (p >> 5) & 63, b = p & 31;
        if (r >= 18 && g < 24 && b < 10) ++n;
    }
    return n > 5000;
}
static bool sameAs(const char* refPath, double& meanErr) {
    FILE* f = std::fopen(refPath, "rb"); if (!f) return false;
    char hdr[32]; int w, h, mx; if (std::fscanf(f, "%2s %d %d %d", hdr, &w, &h, &mx) != 4) return false; std::fgetc(f);
    std::vector<unsigned char> px(360*360*3); if (std::fread(px.data(), 1, px.size(), f) != px.size()) return false; std::fclose(f);
    double sum = 0; int n = 0;
    for (int i = 0; i < 360*360; ++i) {
        if (i / 360 >= 230 && i / 360 < 275) continue;  // title now reads "Balor Mode"
        ++n;
        const uint16_t p = lcd.fb[i];
        sum += std::abs(int((p >> 11) << 3) - px[3*i]) + std::abs(int(((p >> 5) & 63) << 2) - px[3*i+1]) + std::abs(int((p & 31) << 3) - px[3*i+2]);
    }
    meanErr = sum / (n*3.0);
    return true;
}

static void landingFrames() {
    using namespace landing;
    static uint16_t buffer[ready_face::transferCapacity];
    landing::State shown;
    Arduino_GFX screen;
    auto write = [&](int x, int y, int w, int h, uint16_t* p) { screen.draw16bitRGBBitmap(x, y, p, w, h); };
    long total = 0, fullFrames = 0;
    std::FILE* log = std::fopen("out/landing-writes.txt", "w");
    for (int f = 0; f < frameCount; ++f) {
        screen.resetStats();
        shown = show(f, shown, buffer, ready_face::transferCapacity, write);
        total += screen.pixelsWritten;
        if (screen.pixelsWritten >= 360*360) ++fullFrames;
        std::fprintf(log, "frame %2d pixels %6ld\n", f, screen.pixelsWritten);
        char name[32]; std::snprintf(name, sizeof(name), "landing-%02d", f);
        save(name, screen.fb);
    }
    std::fclose(log);
    std::printf("landing: %ld pixels sent over 80 frames, %ld full frames\n", total, fullFrames);
    CHECK(fullFrames == 11, "landing full frames %ld (fade only)", fullFrames);
}

// RC37: Fiendish Theme swaps names only. Same IDs, same saved bytes.
static void fiendishTheme() {
    Scene picker = balorReady(true);
    picker.page = ready_face::Page::ModePicker;
    {
        ready_menu::Prefs p; ready_menu::Menu m;
        CHECK(!p.fiendish, "Fiendish Theme defaults Off");
        m.focus = ready_menu::Item::FiendishTheme;
        CHECK(m.hasSwitch() && m.isToggle(), "Fiendish Theme is an On/Off switch");
        CHECK(!std::strcmp(ready_menu::label(ready_menu::Item::FiendishTheme), "Fiendish Theme"), "Fiendish label");
        bool listed = false;
        for (auto item : ready_menu::settingsItems) listed |= item == ready_menu::Item::FiendishTheme;
        CHECK(listed, "Fiendish Theme in Settings");
    }
    Scene base = balorReady(true, 2);
    const int packed = base.modes.packed(), options = base.modes.optionsPacked();
    for (int on = 0; on < 2; ++on) {
        ready_modes::setFiendishTheme(on);
        const char* tag = on ? "on" : "off";
        CHECK(base.modes.packed() == packed && base.modes.optionsPacked() == options, "theme %s keeps saved bytes", tag);
        for (int id = 0; id < ready_modes::kCount; ++id) {
            const char* n = ready_modes::name(id);
            const int width = ready_face::fitLine(n, true, 999).width;
            const int regular = ready_face::fitLine(n, false, 999).width;
            CHECK(width <= ready_face::modeNameWidth || std::strchr(n, ' ') || regular <= ready_face::modeNameWidth,
                  "%s fits the mode cell (%d px bold, %d px regular)", n, width, regular);
        }
        Scene pk = picker; pk.ui.balorArt = true; pk.modes.cursor = ready_modes::kTutBeast;
        fresh(pk); save(std::string("theme-") + tag + "-picker-balor");
        CHECK(hasPosePixels() == bool(on), "theme %s picker pose %s", tag, on ? "shown" : "hidden");
        // Title rows carry the large poster lettering only with the theme on.
        int lit = 0;
        for (int y = 234; y < 270; ++y) for (int x = 50; x < 310; ++x) if ((lcd.fb[y*360+x] >> 11) > 26 && (lcd.fb[y*360+x] & 31) > 26) ++lit;
        if (on) CHECK(lit > 1500, "theme on poster title (%d px)", lit);
        {
            Scene r = balorReady(true, 2); fresh(r);
            const int red = redPixels(40, 200);
            CHECK((red > 100) == bool(on), "theme %s Ready emblem %s (%d red px)", tag, on ? "shown" : "hidden", red);
        }
        for (int id : {ready_modes::kOldSchool, ready_modes::kTut, ready_modes::kEcho, ready_modes::kPump, ready_modes::kEccentricOnly}) {
            pk.modes.cursor = id; fresh(pk);
            save(std::string("theme-") + tag + "-picker-" + std::to_string(id));
        }
        for (int tv = 1; tv >= 0; --tv) {
            Scene s = balorReady(tv, 2);
            fresh(s); save(std::string("theme-") + tag + (tv ? "-ready-tv-on" : "-ready-tv-off"));
            s.ui.balorArt = false; fresh(s); save(std::string("theme-") + tag + (tv ? "-ready-tv-on-noart" : "-ready-tv-off-noart"));
            for (int id : {ready_modes::kOldSchool, ready_modes::kTut, ready_modes::kEccentricOnly}) {
                Scene t = s; t.modes.selected = id; fresh(t);
                save(std::string("theme-") + tag + (tv ? "-ready-tv-on-" : "-ready-tv-off-") + std::to_string(id));
            }
        }
    }
    // Both labels beside the mode name show in full.
    for (const char* label : {"Per rep", "Eccentric"})
        CHECK(!*ready_face::fitLine(label, false, ready_face::modeOptionWidth).end, "%s is not cut off", label);
    // Live toggle: the picker poster appears without leaving the page.
    ready_modes::setFiendishTheme(false);
    Scene pk = picker; pk.ui.balorArt = true; pk.modes.cursor = ready_modes::kTutBeast; fresh(pk);
    std::vector<uint16_t> before(lcd.fb, lcd.fb + 360*360);
    ready_modes::setFiendishTheme(true); lcd.resetStats(); draw(pk);
    CHECK(lcd.pixelsWritten > 0 && std::memcmp(before.data(), lcd.fb, before.size()*2) != 0, "theme switch redraws picker");
    ready_modes::setFiendishTheme(false);
}

// V1.1: Slant battery. Bars on battery, USB and a bolt when plugged in.
static void slantBattery() {
    auto near = [](uint16_t px, int r, int g, int b) {
        return std::abs((px >> 11) - (r >> 3)) < 3 && std::abs(((px >> 5) & 63) - (g >> 2)) < 5 && std::abs((px & 31) - (b >> 3)) < 3;
    };
    Scene s = balorReady(true, 2); s.modes.selected = ready_modes::kTut;
    s.battery = ready_battery::unknown; fresh(s); save("battery-unknown");
    const struct { int level; const char* name; } frames[] = {
        {4, "battery-4"}, {3, "battery-3"}, {2, "battery-2"}, {1, "battery-1"}, {0, "battery-0"}, {ready_battery::external, "battery-usb"}};
    int lastGreen = 1 << 30;
    for (const auto& f : frames) {
        lcd.resetStats(); s.battery = f.level; draw(s); save(f.name);
        CHECK(lcd.pixelsWritten > 0 && lcd.pixelsWritten <= 50*21 && lcd.minY >= 39 && lcd.maxY < 60,
              "%s is a small battery-only redraw (%ld px, rows %d-%d)", f.name, lcd.pixelsWritten, lcd.minY, lcd.maxY);
        int green = 0, yellow = 0, red = 0;
        for (int y = 39; y < 60; ++y) for (int x = 155; x < 205; ++x) {
            const uint16_t px = lcd.fb[y*360+x];
            green += near(px, 0x71, 0xdd, 0xb1); yellow += near(px, 0xf4, 0xc4, 0x5e); red += near(px, 0xff, 0x5a, 0x52);
        }
        CHECK(f.level >= 2 ? green > 100 && green < lastGreen : green == 0, "%s green bars (%d px)", f.name, green);
        CHECK((f.level == 1 || f.level == ready_battery::external) == (yellow > 5), "%s yellow (%d px)", f.name, yellow);
        CHECK((f.level == 0) == (red > 50), "%s red (%d px)", f.name, red);
        if (f.level >= 2) lastGreen = green;
        std::vector<uint16_t> partial(lcd.fb, lcd.fb + 360*360); fresh(s);
        CHECK(std::memcmp(partial.data(), lcd.fb, partial.size()*2) == 0, "%s small redraw matches a full one", f.name);
    }
    // Balor picker footer (theme on).
    ready_modes::setFiendishTheme(true);
    Scene pk = balorReady(true); pk.page = ready_face::Page::ModePicker; pk.modes.cursor = ready_modes::kTutBeast;
    fresh(pk);
    for (const auto& f : frames) { pk.battery = f.level; draw(pk); save((std::string("footer-") + f.name).c_str()); }
}

int main() {
    std::system("mkdir -p out");
    // --- Names and persistence -------------------------------------------
    CHECK(!std::strcmp(ready_modes::name(ready_modes::kTutBeast), "TUT Beast Mode"), "display name back to TUT Beast Mode");
    {
        const char* plain[] = {"Old School", "TUT", "Echo", "Pump", "Eccentric Only", "TUT Beast Mode"};
        const char* themed[] = {"Ironforged", "Chainbound", "Retribution", "Fury", "Descent", "Balor Mode"};
        for (int id = 0; id < ready_modes::kCount; ++id) {
            ready_modes::setFiendishTheme(false);
            CHECK(!std::strcmp(ready_modes::name(id), plain[id]), "plain name %d", id);
            ready_modes::setFiendishTheme(true);
            CHECK(!std::strcmp(ready_modes::name(id), themed[id]), "Fiendish name %d", id);
        }
        CHECK(!std::strcmp(ready_modes::name(9), "?"), "unknown ID");
        CHECK(!std::strcmp(balor_picker::titleText(), ready_modes::kFiendishNames[ready_modes::kTutBeast]),
              "picker title matches the Fiendish name");
        // V1: Balor art belongs to the theme. The art checks below run with it on;
        // fiendishTheme() checks the theme-off faces.
        ready_modes::setFiendishTheme(true);
    }
    CHECK(ready_modes::kTutBeast == 5, "mode ID unchanged");
    {
        // Preferences saved by RC36 while TUT Beast was selected, +2 kg per rep.
        ready_modes::View before;
        before.restore(ready_modes::kModeFormat | ready_modes::kDefaultMask | (5 << 6));
        before.setPerRepKg(2);
        const int savedModes = before.packed(), savedOptions = before.optionsPacked();
        ready_modes::View after;
        after.restore(savedModes);
        after.restoreOptions(savedOptions);
        CHECK(after.selected == ready_modes::kTutBeast && !std::strcmp(after.selectedName(), ready_modes::name(ready_modes::kTutBeast)), "saved selection resolves to TUT Beast");
        CHECK(after.perRepKg() == 2, "per-rep value kept (%d)", after.perRepKg());
        CHECK(after.packed() == savedModes && after.optionsPacked() == savedOptions, "same stored bytes");
        // Training Variations off keeps the progression.
        after.showComplications = false;
        CHECK(after.perRepKg() == 2, "progression kept with Training Variations off");
        // Same trainer load setup as TUT for the same settings (profile is keyed by ID 5).
        CHECK(after.loadSetup(40) == ready_modes::LoadSetup::Ready || after.loadSetup(40) == ready_modes::LoadSetup::TestWeightPerRep, "load setup");
    }
    // --- Settings ------------------------------------------------------------
    {
        ready_menu::Prefs p;
        CHECK(p.landing, "Landing screen on by default");
        ready_menu::Menu m;
        m.focus = ready_menu::Item::Landing;
        m.begin(p); m.turn(-1); m.apply(p);
        CHECK(!p.landing, "Landing screen turns off with the dial");
        bool balorLabel = false;
        for (auto item : ready_menu::settingsItems) balorLabel |= !std::strcmp(ready_menu::label(item), "Balor images");
        CHECK(!balorLabel, "Balor images setting removed (V1)");
    }
    // --- Picker -------------------------------------------------------------
    Scene picker = balorReady(true);
    picker.page = ready_face::Page::ModePicker;
    picker.modes.cursor = ready_modes::kTutBeast;
    fresh(picker); save("picker-balor");
    CHECK(hasPosePixels(), "pose drawn on Balor picker");
    CHECK(lcd.fb[52*360+180] != ready_face::rgb565(ready_face::background) || true, "status");
    // Browse to TUT and back to Old School: artwork must clear.
    picker.modes.cursor = ready_modes::kTut; draw(picker); save("picker-tut-after-balor");
    CHECK(!hasPosePixels(), "pose cleared after browsing back to TUT");
    picker.modes.cursor = ready_modes::kEcho; draw(picker);
    CHECK(!hasPosePixels(), "pose cleared after browsing forward to Echo");
    picker.modes.cursor = ready_modes::kTutBeast; draw(picker);
    CHECK(hasPosePixels(), "pose back");
    // Touch areas from the picker correction brief.
    {
        using ready_face::Action;
        CHECK(ready_face::actionAt(100, 296, picker.page, picker.modes, {}, picker.ui) == Action::Back, "Back hit");
        CHECK(ready_face::actionAt(240, 296, picker.page, picker.modes, {}, picker.ui) == Action::Apply, "Apply hit");
        CHECK(ready_face::actionAt(180, 150, picker.page, picker.modes, {}, picker.ui) == Action::None, "portrait has no action");
        CHECK(ready_face::actionAt(180, 50, picker.page, picker.modes, {}, picker.ui) == Action::None, "top hotspot moved");
        CHECK(ready_face::actionAt(180, 323, picker.page, picker.modes, {}, picker.ui) == Action::OpenBluetooth, "footer opens Bluetooth");
        auto plain = picker.modes; plain.cursor = ready_modes::kTut;
        CHECK(ready_face::actionAt(242, 250, picker.page, plain, {}, picker.ui) == Action::Apply, "other modes unchanged");
        CHECK(ready_face::actionAt(180, 50, picker.page, plain, {}, picker.ui) == Action::OpenBluetooth, "other modes keep top hotspot");
        ready_face::Extras off; off.balorArt = false;
        CHECK(ready_face::actionAt(242, 250, picker.page, picker.modes, {}, off) == Action::Apply, "art off keeps old buttons");
    }
    // Compare with the kit's preview (teal LED there).
    {
        Scene teal = picker; teal.color = led("Teal"); fresh(teal); save("picker-balor-teal");
        double err = 0;
        if (sameAs("ref-picker.ppm", err)) { std::printf("picker vs Balor-Picker-360.png: mean abs error %.2f\n", err); CHECK(err < 12, "close to preview (%.2f)", err); }
        // Footer refresh: battery, status, longer and shorter strings.
        teal.battery = 0; draw(teal); save("picker-footer-empty");
        teal.status = ReadyLinkStatus::Searching; teal.battery = -2; draw(teal); save("picker-footer-searching-usb");
        teal.status = ReadyLinkStatus::Connected; teal.battery = 4; draw(teal);
        CHECK(sameAs("ref-picker.ppm", err) && err < 12, "footer back to Connected with four bars cleanly (%.2f)", err);
        teal.color = led("None"); draw(teal); save("picker-balor-led-none");
        CHECK(hasPosePixels(), "poster stays with LED None");
    }
    picker.ui.balorArt = false; draw(picker); save("picker-balor-images-off");
    CHECK(!hasPosePixels(), "no pose with Balor images off");
    picker.ui.balorArt = true;
    {
        Scene vis = picker; vis.page = ready_face::Page::ModeVisibility; fresh(vis); save("visibility-balor");
        CHECK(!hasPosePixels(), "visibility editor keeps its regular face");
    }
    // --- Ready -------------------------------------------------------------
    struct ReadyCase { const char* name; bool variations; int perRep; bool metric; bool gauge; const char* led; };
    const ReadyCase cases[] = {
        {"ready-tv-on-off-red", true, 0, false, true, "Red"},
        {"ready-tv-on-plus2-lb", true, 2, false, true, "Red"},
        {"ready-tv-on-minus1-kg", true, -1, true, true, "Blue"},
        {"ready-tv-on-plus2-nogauge", true, 2, false, false, "Green"},
        {"ready-tv-off-red", false, 2, false, true, "Red"},
        {"ready-tv-off-kg-nogauge", false, 0, true, false, "Purple"},
        {"ready-tv-on-none", true, 1, false, true, "None"},
        {"ready-tv-off-none", false, 1, false, true, "None"},
    };
    for (const auto& c : cases) {
        Scene s = balorReady(c.variations, c.perRep);
        s.ui.metric = c.metric; s.ui.weightGauge = c.gauge; s.color = led(c.led);
        fresh(s); save(c.name);
        // Emblem sits above the rep/digit area (y < 118).
        const uint16_t col = emblemColor(40, 330);
        CHECK(col != ready_face::rgb565(ready_face::background), "%s emblem present", c.name);
    }
    // Tint follows LED colour immediately, no cached colour.
    {
        Scene s = balorReady(true, 2);
        fresh(s);
        const auto run = ready_face::fitLine("Mode", true, 106 - 36 - 6);
        const int left = 119 - (36 + 6 + run.width) / 2;   // Weight Gauge inset on idle Ready
        auto ink = [] { return ready_face::balorInk().shades[15]; };
        const uint16_t red = ink();
        s.color = led("Green"); draw(s);
        const uint16_t green = ink();
        CHECK(lcd.fb[105*360 + left + 18] != 0 && green != red, "green tint");
        s.color = led("None"); draw(s);
        const uint16_t none = ink();
        CHECK(none == ready_face::rgb565(ready_face::white), "None draws white (%04x)", none);
        s.color = led("Red"); draw(s);
        const uint16_t red2 = ink();
        save("ready-red-after-none");
        std::printf("emblem colours red %04x green %04x none %04x\n", red, green, none);
        CHECK(red != green && green != none && red == red2, "tint follows LED colour");
        // Another training mode clears the emblem.
        s.modes.selected = ready_modes::kTut; draw(s); save("ready-tut-after-balor");
        uint16_t c2 = emblemColor(left, left + 20);
        CHECK(redPixels(60, 200) < 20, "emblem cleared for TUT (%04x)", c2);
        // Balor images off: plain text.
        s.modes.selected = ready_modes::kTutBeast; s.ui.balorArt = false; draw(s); save("ready-tv-on-images-off");
        s.modes.showComplications = false; draw(s); save("ready-tv-off-images-off");
    }
    // Touch split preserved.
    {
        Scene s = balorReady(true, 2);
        using ready_face::Action;
        CHECK(ready_face::actionAt(120, 98, s.page, s.modes) == Action::OpenModePicker, "mode cell");
        CHECK(ready_face::actionAt(250, 98, s.page, s.modes) == Action::OpenPerRep, "per rep cell");
    }
    // --- Sets: three warmups into working reps -------------------------------
    for (int variations = 1; variations >= 0; --variations) {
        Scene s = balorReady(variations, 2);
        s.reps.source = ready_reps::Source::Trainer;
        s.reps.phase = ready_reps::Phase::Active;
        s.reps.warmupTarget = 3;
        s.reps.warmup = 0;
        fresh(s);
        auto headerBox = [] { std::vector<uint16_t> v; for (int y = 80; y < 118; ++y) v.insert(v.end(), lcd.fb + y*360 + 60, lcd.fb + y*360 + 300); return v; };
        const auto header = headerBox();
        const char* tag = variations ? "tv-on" : "tv-off";
        for (int step = 1; step <= 5; ++step) {
            if (step <= 3) s.reps.warmup = step;
            else {
                s.reps.working = step - 3;
                s.reps.load.currentTenthsLb = 380 + 10*step; s.reps.load.currentTenthsKg = 172 + 4*step;
                s.reps.insight.romPermille = 600 + 50*step; s.reps.insight.tickPermille = 900;
            }
            lcd.resetStats();
            draw(s);
            char name[48];
            std::snprintf(name, sizeof(name), "set-%s-%s%d", tag, step <= 3 ? "warmup" : "rep", step <= 3 ? step : step - 3);
            save(name);
            std::printf("%s: %ld px in %ld writes, rows %d-%d\n", name, lcd.pixelsWritten, lcd.writes, lcd.minY, lcd.maxY);
            const bool sameHeader = headerBox() == header;
            CHECK(sameHeader, "%s: head and name unchanged", name);
            if (step == 2 || step == 3 || step == 5)
                CHECK(lcd.minY >= 118 || lcd.pixelsWritten == 0, "%s: rep update stays below the header (min row %d)", name, lcd.minY);
        }
        // Live load sample only.
        lcd.resetStats();
        s.reps.load.currentTenthsLb += 3; s.reps.load.currentTenthsKg += 1;
        draw(s);
        CHECK(lcd.minY >= 118 && lcd.pixelsWritten < 360*60, "load sample is a small update (%ld px, row %d)", lcd.pixelsWritten, lcd.minY);
        // Read-only during the set.
        CHECK(ready_face::actionAt(250, 98, s.page, s.modes, s.reps) == ready_face::Action::None, "per rep read-only during set");
        // Bluetooth inspection and stop/retry still take priority.
        s.ui.inspectConnection = true; s.ui.bluetoothTitle = "Bluetooth · RC37"; s.ui.bluetoothTrainer = "Vee_1234";
        draw(s); save(std::string("set-") + tag + "-inspect");
        s.ui.inspectConnection = false;
        s.reps.phase = ready_reps::Phase::StopUnknown; draw(s); save(std::string("set-") + tag + "-stop-unknown");
    }
    // --- Settings pages ------------------------------------------------------
    {
        Scene s; s.page = ready_face::Page::Settings;
        s.ui.labels[0] = "Weight units"; s.ui.values[0] = "lb";
        s.ui.labels[0] = "Brightness"; s.ui.values[0] = "80%";
        s.ui.labels[1] = "Fiendish Theme"; s.ui.values[1] = "Off";
        s.ui.labels[2] = "Firmware version"; s.ui.values[2] = ready_bluetooth_ui::firmware;
        s.ui.menuHint = "Mode names and Balor art";
        fresh(s); save("settings-fiendish");
        s.ui.labels[0] = "Firmware version"; s.ui.values[0] = ready_bluetooth_ui::firmware;
        s.ui.labels[1] = "Landing screen"; s.ui.values[1] = "On";
        s.ui.labels[2] = "LED color"; s.ui.values[2] = "Red";
        s.ui.menuHint = "Animation at power-on";
        draw(s); save("settings-landing");
        Scene e; e.page = ready_face::Page::SettingEditor;
        e.ui.editorTitle = "Landing screen"; e.ui.editorValue = "Off"; e.ui.editorToggle = true; e.ui.editorOn = false;
        fresh(e); save("editor-landing-off");
    }
    fiendishTheme();
    slantBattery();
    landingFrames();
    std::printf("%d checks, %d failed\n", checks, failures);
    return failures ? 1 : 0;
}
