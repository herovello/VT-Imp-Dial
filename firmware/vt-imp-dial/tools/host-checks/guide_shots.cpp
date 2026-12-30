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
        out.any = led_presets::screenColors(s, out.visible);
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
    int battery = 4;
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
static void menuShot(const std::string& name, ready_menu::Group group, ready_menu::Item focus, const char* hint = "",
                     const char* color = "Blue") {
    Scene s = base(); s.color = led(color);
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
    // gesture: optional note for tools/guide_pngs.py, such as "swipe-up",
    // "turn-cw" or "tap:180:98" (x:y on the 360x360 screen).
    void frame(const Scene& s, int ms, const char* gesture = "") {
        ready_face::draw(lcd, s.lb, s.status, s.page, s.color.name, s.color.any ? s.color.visible : nullptr,
                         false, s.modes, s.feedback, s.reps, s.battery, s.ui);
        char buf[16]; std::snprintf(buf, sizeof(buf), "-%02d", n++);
        save("anim-" + name + buf);
        std::fprintf(times, "%d %s\n", ms, gesture);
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
            a.frame(s, 560);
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
        e.ui.editorValue = "On"; e.ui.editorOn = true; e.ui.editorHint = "Ironforged · Balor Mode";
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

static void fillMenu(Scene& s, ready_menu::Menu& menu, const char* hint = "") {
    ready_menu::Prefs prefs;
    static char values[3][24];
    for (int row = 0; row < 3; ++row) {
        const auto item = menu.neighbor(row - 1);
        s.ui.labels[row] = ready_menu::label(item);
        ready_menu::value(values[row], sizeof(values[row]), item, prefs, s.modes, false, s.color.name);
        s.ui.values[row] = values[row];
    }
    s.ui.menuHint = hint;
}

static void moreAnimations() {
    ready_modes::setFiendishTheme(false);
    // Changing mode: tap the mode name, turn, Apply.
    {
        Anim a("mode-change");
        Scene s = base(); startClean(s);
        a.frame(s, 1000);
        a.frame(s, 500, "tap:110:98");
        s.page = ready_face::Page::ModePicker; startClean(s); a.frame(s, 700);
        s.modes.cursor = ready_modes::kTut; a.frame(s, 500, "turn-cw");
        s.modes.cursor = ready_modes::kTutBeast; a.frame(s, 500, "turn-cw");
        s.modes.cursor = ready_modes::kEcho; a.frame(s, 900);
        a.frame(s, 500, "tap:240:250");
        s.page = ready_face::Page::Ready; s.modes.selected = ready_modes::kEcho; startClean(s); a.frame(s, 1800);
    }
    // Turning the weight: slow clicks by 1 lb, then a brisk turn by 5 lb.
    {
        Anim a("weight");
        Scene s = base(); s.lb = 40; startClean(s);
        a.frame(s, 900);
        for (int lb = 41; lb <= 43; ++lb) { s.lb = lb; a.frame(s, 420, "turn-cw"); }
        a.frame(s, 500);
        const int fast[] = {44, 45, 50, 55, 60, 65, 70};
        for (int lb : fast) { s.lb = lb; a.frame(s, 160, "turn-cw-fast"); }
        a.frame(s, 900);
        const int back[] = {69, 68, 67, 65, 60, 55, 50};
        for (int lb : back) { s.lb = lb; a.frame(s, lb >= 67 ? 380 : 160, lb >= 67 ? "turn-ccw" : "turn-ccw-fast"); }
        a.frame(s, 1500);
    }
    // Rep counts: working reps 1 to 10 with Stop at top at rep 10.
    {
        Anim a("reps");
        Scene s = base(); s.ui.stopAtRep = 10;
        s.reps.source = ready_reps::Source::Trainer; s.reps.phase = ready_reps::Phase::Active;
        s.reps.warmupTarget = 3; s.reps.warmup = 3; s.reps.working = 0;
        s.reps.load.currentTenthsLb = 400; s.reps.load.currentTenthsKg = 181;
        s.reps.insight.tickPermille = 900; s.reps.insight.romPermille = 300;
        startClean(s);
        for (int r = 1; r <= 10; ++r) {
            s.reps.pendingRep = true; s.reps.insight.romPermille = 940; a.frame(s, 420);
            s.reps.pendingRep = false; s.reps.working = r; s.reps.insight.romPermille = 380;
            a.frame(s, r == 10 ? 1880 : 660);
        }
    }
    // Getting around: swipes from Home to each page and back.
    {
        Anim a("navigate");
        Scene home = base();
        Scene timer = base(); timer.page = ready_face::Page::Timer;
        timer.ui.clock.duration = 90; timer.ui.clock.seconds = 90; timer.ui.clock.selectedPreset = 2;
        Scene watch = base(); watch.page = ready_face::Page::Stopwatch;
        watch.ui.clock.state = ready_clocks::State::Running; watch.ui.clock.seconds = 83;
        watch.ui.clock.topLap = 3; watch.ui.clock.lapRowsMs = {21480, 30120, 31400};
        watch.ui.clock.progress = ready_clocks::ringSteps * 23 / 60;
        Scene settings = base(); settings.page = ready_face::Page::Settings;
        { ready_menu::Menu m; m.selectGroup(ready_menu::Group::Settings); m.focus = ready_menu::Item::Bluetooth; fillMenu(settings, m); }
        Scene training = base(); training.page = ready_face::Page::Training;
        { ready_menu::Menu m; m.selectGroup(ready_menu::Group::Training); m.focus = ready_menu::Item::RepBeats; fillMenu(training, m); }
        struct Step { Scene* to; const char* gesture; };
        const Step steps[] = {{&timer, "swipe-up"}, {&home, "swipe-down"}, {&watch, "swipe-down"}, {&home, "swipe-up"},
                              {&settings, "swipe-left"}, {&home, "swipe-right"}, {&training, "swipe-right"}, {&home, "swipe-left"}};
        Scene* at = &home; startClean(home); a.frame(home, 900);
        for (const auto& st : steps) {
            a.frame(*at, 650, st.gesture);
            startClean(*st.to); a.frame(*st.to, 1200);
            at = st.to;
        }
    }
    // Stopwatch: start, then laps.
    {
        Anim a("stopwatch");
        Scene s = base(); s.page = ready_face::Page::Stopwatch; startClean(s);
        a.frame(s, 900);
        a.frame(s, 450, "tap:180:291");
        s.ui.clock.state = ready_clocks::State::Running;
        std::array<uint64_t, ready_clocks::visibleLaps> laps{};
        unsigned lapCount = 0; uint64_t lastLapMs = 0;
        for (int t = 0; t <= 12; ++t) {
            s.ui.clock.seconds = t; s.ui.clock.progress = ready_clocks::ringSteps * t / 60;
            const bool lap = t == 4 || t == 8 || t == 11;
            a.frame(s, lap ? 550 : 800, lap ? "tap:244:291" : "");
            if (lap) {
                const uint64_t ms = uint64_t(t) * 1000 + 120;
                for (int i = int(laps.size()) - 1; i > 0; --i) laps[i] = laps[i - 1];
                laps[0] = ms - lastLapMs; lastLapMs = ms; ++lapCount;
                s.ui.clock.topLap = lapCount; s.ui.clock.lapRowsMs = laps;
                a.frame(s, 450);
            }
        }
        a.frame(s, 1500);
    }
    // Timer favourites: turn to a new time, hold a favourite to save it there.
    {
        Anim a("timer-favorite");
        Scene s = base(); s.page = ready_face::Page::Timer;
        auto& c = s.ui.clock;
        c.duration = 90; c.seconds = 90; c.selectedPreset = 2; startClean(s);
        a.frame(s, 1100);
        const int times[] = {105, 120};
        for (int t : times) { c.duration = t; c.seconds = t; c.selectedPreset = -1; a.frame(s, 550, "turn-cw"); }
        a.frame(s, 800);
        c.pressX = 110; c.pressY = 247; a.frame(s, 1200, "hold:110:231");
        c.pressX = -1; c.presets[0] = 120; c.justSaved = 0; c.selectedPreset = 0; a.frame(s, 1300);
        c.justSaved = -1; a.frame(s, 900);
        a.frame(s, 450, "tap:180:231");
        c.duration = 60; c.seconds = 60; c.selectedPreset = 1; a.frame(s, 1000);
        a.frame(s, 450, "tap:110:231");
        c.duration = 120; c.seconds = 120; c.selectedPreset = 0; a.frame(s, 1800);
    }
    // Scrolling the Settings and Training lists.
    for (int g = 0; g < 2; ++g) {
        const bool training = g == 1;
        Anim a(training ? "training" : "settings");
        Scene s = base(); s.page = training ? ready_face::Page::Training : ready_face::Page::Settings;
        ready_menu::Menu m; m.selectGroup(training ? ready_menu::Group::Training : ready_menu::Group::Settings);
        m.focus = training ? ready_menu::trainingItems[0] : ready_menu::settingsItems[0];
        fillMenu(s, m); startClean(s); a.frame(s, 900);
        const int count = training ? ready_menu::trainingCount : ready_menu::settingsCount;
        for (int i = 1; i < count; ++i) {
            m.move(1);
            const char* hint = m.focus == ready_menu::Item::FiendishTheme ? "Mode names and Balor art" :
                               m.focus == ready_menu::Item::Landing ? "Animation at power-on" :
                               m.focus == ready_menu::Item::Complications ? "Show adjustment beside mode" :
                               m.focus == ready_menu::Item::RepCounter ? "Through the speaker · warm-ups beep" : "";
            fillMenu(s, m, hint); a.frame(s, 620, "turn-cw");
        }
        a.frame(s, 1200);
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
    // V1.1 colours, in the picker and on Ready
    const char* newColors[][2] = {{"RGB", "rgb"}};
    for (const auto& c : newColors) {
        Scene s = base(); s.color = led(c[0]); s.lb = 220; shot(std::string("ready-") + c[1], s);
        s.page = ready_face::Page::LedPicker; shot(std::string("led-picker-") + c[1], s);
    }

    // V1.1: a color of your own
    {
        custom_color::Choice choice;
        Scene s = base(); s.page = ready_face::Page::LedPicker;
        s.color = {"Custom", {}, false}; s.ui.customEntry = &choice;
        shot("led-picker-custom", s);
        custom_color::Editor e; e.begin(choice);
        s.page = ready_face::Page::CustomColor; s.ui.customEntry = nullptr; s.ui.customEditor = &e;
        e.turn(1); shot("custom-kind", s);
        e.next(); shot("custom-color", s);
        e.next(); shot("custom-shade", s);
        for (int i = 0; i < 5; ++i) e.next();
        shot("custom-preview", s);
    }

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
        Scene b = base(); b.page = ready_face::Page::SettingEditor;
        b.ui.editorTitle = "Rep beats"; b.ui.editorValue = "On"; b.ui.editorToggle = b.ui.editorOn = b.ui.hapticEditor = true;
        b.ui.editorHint = "A tap at the top of each rep";
        shot("editor-rep-beats", b);
        Scene t = base(); t.page = ready_face::Page::SettingEditor;
        t.ui.editorTitle = "Fiendish Theme"; t.ui.editorValue = "On"; t.ui.editorToggle = true; t.ui.editorOn = true;
        t.ui.editorHint = "Ironforged · Balor Mode";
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
        b.ui.bluetoothTitle = "Bluetooth · V1.1"; b.ui.bluetoothTrainer = "Vee_0000ABCD_12345678";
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

    // Battery stages and USB
    { Scene s = base(); s.battery = ready_battery::external; shot("battery-usb", s); s.battery = 2; shot("battery-2", s); s.battery = 1; shot("battery-1", s); s.battery = 0; shot("battery-0", s); }

    // Fiendish Theme
    ready_modes::setFiendishTheme(true);
    { Scene s = base(); s.color = led("RGB"); s.color.name = "Tiamat"; s.page = ready_face::Page::LedPicker; shot("led-picker-tiamat", s); }
    { Scene s = base(ready_modes::kTutBeast); s.color = led("Red"); s.page = ready_face::Page::ModePicker; shot("fiendish-picker-balor", s); }
    { Scene s = base(ready_modes::kOldSchool); s.color = led("Red"); s.page = ready_face::Page::ModePicker; shot("fiendish-picker-ironforged", s); }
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
    moreAnimations();
    std::printf("guide screens written to guide-out/\n");
    return 0;
}
