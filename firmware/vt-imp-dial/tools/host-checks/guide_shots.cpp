// Screens for the illustrated guide. Renders the real ready_face.hpp drawing
// code into a 360x360 framebuffer on the build machine, the same way render.cpp
// does, and writes one PPM per screen into ./guide-out/.
//
// Build and run from the sketch folder:
//   g++ -std=gnu++17 -O1 -Itools/host-checks -I. tools/host-checks/guide_shots.cpp -o /tmp/guide-shots
//   /tmp/guide-shots
// Then convert to round PNGs with tools/guide_pngs.py.
#include "host_stubs.hpp"
#include "ready_fault.hpp"
#include "ready_face.hpp"
#include "landing.hpp"
#include "ready_led_colors.hpp"
#include <cstdio>
#include <string>

static Arduino_GFX lcd;

static void save(const std::string& name, const uint16_t* fb = lcd.fb) {
    const std::string path = "guide-out/" + name + ".ppm";
    FILE* f = std::fopen(path.c_str(), "wb");
    std::fprintf(f, "P6 360 360 255\n");
    for (int i = 0; i < 360 * 360; ++i) {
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
        for (int i = 0; i < 3; ++i)
            for (int shift = 0; shift <= 16; shift += 8) {
                const uint32_t c = (s.rgb[i] >> shift) & 0xff;
                out.visible[i] |= uint32_t(c * s.brightness + 0.5f) << shift;
            }
        out.any = out.visible[0] || out.visible[1] || out.visible[2];
    }
    return out;
}

struct Scene {
    double lb = 40;
    ReadyLinkStatus status = ReadyLinkStatus::Connected;
    ready_face::Page page = ready_face::Page::Ready;
    Led color = led("Blue");
    ready_modes::View modes;
    ready_reps::View reps;
    ready_face::Extras ui;
    const char* feedback = nullptr;
    int battery = 82;
};

static Scene base(int mode = ready_modes::kOldSchool, bool shortcut = true) {
    Scene s;
    s.modes.restore(ready_modes::kModeFormat | ready_modes::kDefaultMask | (mode << 6));
    s.modes.firstLoadCheck = false;
    s.modes.showComplications = shortcut;
    s.modes.cursor = mode;
    s.reps.status = ready_reps::Status::Receiving;
    s.reps.pickupPrompt = ready_reps::PickupPrompt::Move;
    return s;
}

static void shot(const std::string& name, const Scene& s) {
    ready_face::begin(lcd);
    ready_face::lastModes = {};
    ready_face::lastReps = {};
    ready_face::draw(lcd, s.lb, s.status, s.page, s.color.name, s.color.any ? s.color.visible : nullptr,
                     false, s.modes, s.feedback, s.reps, s.battery, s.ui);
    save(name);
}

// Fill a menu page the way the sketch does: the focused row in the middle.
static void menuShot(const std::string& name, ready_menu::Group group, ready_menu::Item focus, const char* hint = "") {
    Scene s = base();
    s.page = group == ready_menu::Group::Training ? ready_face::Page::Training : ready_face::Page::Settings;
    ready_menu::Menu menu;
    menu.selectGroup(group);
    menu.focus = focus;
    ready_menu::Prefs prefs;
    static char values[3][24];
    for (int row = 0; row < 3; ++row) {
        const auto item = menu.neighbor(row - 1);
        s.ui.labels[row] = ready_menu::label(item);
        ready_menu::value(values[row], sizeof(values[row]), item, prefs, s.modes, false, s.color.name);
        s.ui.values[row] = values[row];
    }
    s.ui.menuHint = hint;
    shot(name, s);
}


// Animations: frames are drawn one after another without clearing, the way the
// dial updates its screen, and saved as anim-<name>-NN.ppm with a matching
// anim-<name>.txt listing how long each frame shows (ms).
struct Anim {
    std::string name; int n = 0; FILE* times;
    explicit Anim(const std::string& n_) : name(n_) { times = std::fopen(("guide-out/anim-" + name + ".txt").c_str(), "w"); }
    ~Anim() { std::fclose(times); }
    void frame(const Scene& s, int ms) {
        ready_face::draw(lcd, s.lb, s.status, s.page, s.color.name, s.color.any ? s.color.visible : nullptr,
                         false, s.modes, s.feedback, s.reps, s.battery, s.ui);
        char buf[16]; std::snprintf(buf, sizeof(buf), "-%02d", n++);
        save("anim-" + name + buf);
        std::fprintf(times, "%d\n", ms);
    }
};
static void startClean(const Scene& s) {
    ready_face::begin(lcd);
    ready_face::lastModes = {};
    ready_face::lastReps = {};
    ready_face::draw(lcd, s.lb, s.status, s.page, s.color.name, s.color.any ? s.color.visible : nullptr,
                     false, s.modes, s.feedback, s.reps, s.battery, s.ui);
}

static void animations() {
    ready_modes::setFiendishTheme(false);
    // A set: pickup, three warmups, working reps with the grey number at the top.
    {
        Anim a("set");
        Scene s = base(); startClean(s);
        s.reps.pickupPrompt = ready_reps::PickupPrompt::Move; a.frame(s, 1100);
        s.reps.pickupPrompt = ready_reps::PickupPrompt::Settle; a.frame(s, 900);
        s.reps.source = ready_reps::Source::Trainer; s.reps.phase = ready_reps::Phase::Active;
        s.reps.warmupTarget = 3;
        for (int w = 0; w <= 3; ++w) { s.reps.warmup = w; a.frame(s, w == 0 ? 700 : 650); }
        const int load[] = {262, 331, 388, 400, 400, 400, 400, 400};
        const int top[] = {900, 930, 960, 950, 940, 920, 900, 880};
        for (int r = 1; r <= 8; ++r) {
            s.reps.pendingRep = true;
            s.reps.insight.romPermille = top[r - 1]; s.reps.insight.tickPermille = 900;
            s.reps.load.currentTenthsLb = load[r - 1]; s.reps.load.currentTenthsKg = load[r - 1] * 10 / 22;
            a.frame(s, 380);
            s.reps.pendingRep = false; s.reps.working = r;
            s.reps.insight.romPermille = 420;
            s.ui.repFlash = true; a.frame(s, 260);
            s.ui.repFlash = false; a.frame(s, 300);
        }
        Scene sum = base(); sum.page = ready_face::Page::Summary;
        sum.ui.summaryTitle = "Old School · 40 lb"; sum.ui.workingReps = 8; sum.ui.summaryReps = "working reps";
        sum.ui.summaryStats = "Range 95% · L 50 / R 50"; sum.ui.summarySpeed = "Speed \xE2\x88\x92" "9%";
        sum.ui.summaryWeight = "Full weight by rep 4"; sum.ui.summaryDetail = "5 of 8 reached 40 lb / cable";
        sum.ui.restTotalMs = 90000;
        for (int t = 90; t >= 87; --t) { sum.ui.remainingSeconds = t; sum.ui.restRemainingMs = t * 1000; a.frame(sum, t == 87 ? 1800 : 1000); }
    }
    // Mode picker turning through the modes.
    {
        Anim a("picker");
        Scene s = base(); s.page = ready_face::Page::ModePicker; startClean(s);
        const int order[] = {ready_modes::kOldSchool, ready_modes::kTut, ready_modes::kTutBeast,
                             ready_modes::kEcho, ready_modes::kPump, ready_modes::kEccentricOnly};
        for (int id : order) { s.modes.cursor = id; a.frame(s, 800); }
    }
    // Fiendish Theme on: the switch, then the Balor Mode picker and Ready.
    {
        Anim a("fiendish");
        Scene e = base(); e.color = led("Red"); e.page = ready_face::Page::SettingEditor;
        e.ui.editorTitle = "Fiendish Theme"; e.ui.editorToggle = true;
        e.ui.editorValue = "Off"; e.ui.editorOn = false; e.ui.editorHint = "Usual names · no Balor art";
        startClean(e); a.frame(e, 1000);
        e.ui.editorValue = "On"; e.ui.editorOn = true; e.ui.editorHint = "Iron · Chained Up · Balor Mode";
        a.frame(e, 1000);
        ready_modes::setFiendishTheme(true);
        Scene p = base(ready_modes::kOldSchool); p.color = led("Red"); p.page = ready_face::Page::ModePicker;
        startClean(p); a.frame(p, 700);
        p.modes.cursor = ready_modes::kTut; a.frame(p, 700);
        p.modes.cursor = ready_modes::kTutBeast; a.frame(p, 1800);
        Scene r = base(ready_modes::kTutBeast); r.color = led("Red"); r.modes.setPerRepKg(2);
        startClean(r); a.frame(r, 1800);
        ready_modes::setFiendishTheme(false);
    }
    // Timer: the last seconds, then Repeat.
    {
        Anim a("timer");
        Scene s = base(); s.page = ready_face::Page::Timer;
        s.ui.clock.duration = 10; s.ui.clock.state = ready_clocks::State::Running; s.ui.clock.selectedPreset = -1;
        s.ui.clock.seconds = 10; s.ui.clock.progress = ready_clocks::ringSteps; startClean(s);
        for (int t = 10; t >= 0; --t) {
            s.ui.clock.seconds = t; s.ui.clock.progress = ready_clocks::ringSteps * t / 10;
            if (t == 0) s.ui.clock.state = ready_clocks::State::Finished;
            a.frame(s, t == 0 ? 2000 : 1000);
        }
    }
}

int main() {
    if (std::system("mkdir -p guide-out") != 0) return 1;
    ready_modes::setFiendishTheme(false);

    // Home / Ready
    { Scene s = base(); shot("ready", s); }
    { Scene s = base(); s.reps.pickupPrompt = ready_reps::PickupPrompt::Waiting; shot("ready-learning", s); }
    { Scene s = base(); s.reps.pickupPrompt = ready_reps::PickupPrompt::Settle; shot("ready-settle", s); }
    { Scene s = base(); s.status = ReadyLinkStatus::Searching; shot("ready-searching", s); }
    { Scene s = base(ready_modes::kOldSchool, false); shot("ready-shortcut-off", s); }
    { Scene s = base(); s.color = led("Green"); s.lb = 62; shot("ready-green-62", s); }
    { Scene s = base(ready_modes::kEcho); shot("ready-echo", s); }

    // Mode picker
    const int pickerModes[] = {ready_modes::kOldSchool, ready_modes::kTut, ready_modes::kTutBeast,
                               ready_modes::kEcho, ready_modes::kPump, ready_modes::kEccentricOnly};
    const char* pickerNames[] = {"old-school", "tut", "tut-beast", "echo", "pump", "eccentric"};
    for (int i = 0; i < 6; ++i) {
        Scene s = base(); s.page = ready_face::Page::ModePicker; s.modes.cursor = pickerModes[i];
        shot(std::string("picker-") + pickerNames[i], s);
    }
    { Scene s = base(); s.page = ready_face::Page::PerRepEditor; s.modes.setPerRepKg(2); shot("per-rep", s); }
    { Scene s = base(); s.page = ready_face::Page::LedPicker; shot("led-picker", s); }

    // A set: countdown, warmups, working reps
    {
        Scene s = base(); s.modes.setPerRepKg(0);
        s.reps.source = ready_reps::Source::Trainer;
        s.reps.phase = ready_reps::Phase::Active;
        s.reps.warmupTarget = 3;
        s.reps.warmup = 2;
        shot("set-warmup-2", s);
        s.reps.warmup = 3; s.reps.working = 4;
        s.reps.load.currentTenthsLb = 400; s.reps.load.currentTenthsKg = 181;
        s.reps.insight.romPermille = 860; s.reps.insight.tickPermille = 900;
        shot("set-working-4", s);
        s.reps.pendingRep = true; s.reps.insight.romPermille = 960;
        shot("set-working-pending-5", s);
        s.reps.pendingRep = false; s.reps.working = 2; s.reps.load.currentTenthsLb = 286; s.reps.load.currentTenthsKg = 130;
        s.reps.insight.romPermille = 700;
        shot("set-loading", s);
    }

    // After the set
    {
        Scene s = base(); s.page = ready_face::Page::Summary;
        s.ui.summaryTitle = "Old School · 40 lb";
        s.ui.workingReps = 10;
        s.ui.summaryReps = "working reps";
        s.ui.summaryStats = "Range 94% · L 51 / R 49";
        s.ui.summarySpeed = "Speed \xE2\x88\x92" "12%";
        s.ui.summaryWeight = "Full weight by rep 1";
        s.ui.summaryDetail = "10 of 10 reached 40 lb / cable";
        s.ui.remainingSeconds = 72; s.ui.restRemainingMs = 72000; s.ui.restTotalMs = 90000;
        shot("summary", s);
    }

    // Clocks
    {
        Scene s = base(); s.page = ready_face::Page::Timer;
        s.ui.clock.duration = 90; s.ui.clock.seconds = 90; s.ui.clock.selectedPreset = 2;
        shot("timer", s);
        s.ui.clock.state = ready_clocks::State::Running; s.ui.clock.seconds = 47; s.ui.clock.progress = ready_clocks::ringSteps * 47 / 90;
        shot("timer-running", s);
        Scene w = base(); w.page = ready_face::Page::Stopwatch;
        w.ui.clock.state = ready_clocks::State::Running; w.ui.clock.seconds = 83;
        w.ui.clock.topLap = 3; w.ui.clock.lapRowsMs = {21480, 30120, 31400};
        w.ui.clock.progress = ready_clocks::ringSteps * 23 / 60;
        shot("stopwatch", w);
    }

    // Menus
    using ready_menu::Group; using ready_menu::Item;
    menuShot("training", Group::Training, Item::Summary);
    menuShot("training-modes", Group::Training, Item::TrainingModes);
    menuShot("training-voice", Group::Training, Item::VoiceControl);
    menuShot("training-stop-at-top", Group::Training, Item::StopAtTop);
    menuShot("training-rep-counter", Group::Training, Item::RepCounter, "Through the speaker · warm-ups beep");
    menuShot("settings", Group::Settings, Item::Brightness);
    menuShot("settings-fiendish", Group::Settings, Item::FiendishTheme, "Mode names and Balor art");
    menuShot("settings-led", Group::Settings, Item::LedColor);
    menuShot("settings-speaker", Group::Settings, Item::Speaker);
    {
        Scene e = base(); e.page = ready_face::Page::SettingEditor;
        e.ui.editorTitle = "Stop at top"; e.ui.editorValue = "8"; e.ui.dialValue = 8;
        e.ui.dialMin = 0; e.ui.dialMax = 99; e.ui.editorHint = "Ends at the top of this rep";
        shot("editor-stop-at-top", e);
        Scene t = base(); t.page = ready_face::Page::SettingEditor;
        t.ui.editorTitle = "Fiendish Theme"; t.ui.editorValue = "On"; t.ui.editorToggle = true; t.ui.editorOn = true;
        t.ui.editorHint = "Iron · Chained Up · Balor Mode";
        shot("editor-fiendish", t);
    }

    // Bluetooth and speaker
    {
        Scene s = base(); s.page = ready_face::Page::Bluetooth;
        s.ui.bluetoothTitle = "Nearby trainers"; s.ui.bluetoothTrainer = "Select the ID on your trainer";
        s.ui.bluetoothDetail = "Turn to browse · tap to select";
        s.ui.labels[0] = "Vee_0000ABCD_12345678"; s.ui.labels[1] = "Vee_0000F00D_87654321"; s.ui.labels[2] = "Search again";
        shot("bluetooth-nearby", s);
        Scene b = base(); b.page = ready_face::Page::Bluetooth;
        b.ui.bluetoothTitle = "Bluetooth · V1"; b.ui.bluetoothTrainer = "Vee_0000ABCD_12345678";
        b.ui.bluetoothDetail = "Connected";
        b.ui.labels[0] = "Search trainers"; b.ui.labels[1] = "Disconnect"; b.ui.labels[2] = "Auto-connect · On";
        shot("bluetooth", b);
        Scene sp = base(); sp.page = ready_face::Page::Speaker;
        sp.ui.speakerStatus = "Connected · AirPods"; sp.ui.speakerVolume = 60;
        shot("speaker", sp);
    }
    {
        Scene f = base(); f.page = ready_face::Page::FirmwareVersion; shot("firmware-version", f);
        Scene d = base(); d.page = ready_face::Page::MachineDiagnostics; shot("diagnostics", d);
    }

    // Charging
    { Scene s = base(); s.battery = -2; shot("charge-usb", s); s.battery = ready_battery::charging + 82; shot("charge-82", s); }

    // Fiendish Theme
    ready_modes::setFiendishTheme(true);
    { Scene s = base(ready_modes::kTutBeast); s.color = led("Red"); s.page = ready_face::Page::ModePicker; shot("fiendish-picker-balor", s); }
    { Scene s = base(ready_modes::kOldSchool); s.color = led("Red"); s.page = ready_face::Page::ModePicker; shot("fiendish-picker-iron", s); }
    { Scene s = base(ready_modes::kTutBeast); s.color = led("Red"); s.modes.setPerRepKg(2); shot("fiendish-ready", s); }
    {
        Scene s = base(ready_modes::kTutBeast); s.color = led("Red");
        s.reps.source = ready_reps::Source::Trainer; s.reps.phase = ready_reps::Phase::Active;
        s.reps.warmupTarget = 3; s.reps.warmup = 3; s.reps.working = 6;
        s.reps.load.currentTenthsLb = 400; s.reps.load.currentTenthsKg = 181;
        s.reps.insight.romPermille = 880; s.reps.insight.tickPermille = 900;
        shot("fiendish-set", s);
    }
    ready_modes::setFiendishTheme(false);

    // Landing animation frames
    {
        static uint16_t buffer[ready_face::transferCapacity];
        landing::State shown;
        Arduino_GFX screen;
        auto write = [&](int x, int y, int w, int h, uint16_t* p) { screen.draw16bitRGBBitmap(x, y, p, w, h); };
        for (int f = 0; f < landing::frameCount; ++f) {
            shown = landing::show(f, shown, buffer, ready_face::transferCapacity, write);
            char name[32]; std::snprintf(name, sizeof(name), "landing-%02d", f);
            save(name, screen.fb);
        }
    }
    animations();
    std::printf("guide screens written to guide-out/\n");
    return 0;
}
