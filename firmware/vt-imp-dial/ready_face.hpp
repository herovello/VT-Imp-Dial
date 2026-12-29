#pragma once

#include "ready_led_face_assets.hpp"
#include "ready_complication_assets.hpp"
#include "ready_menu.hpp"
#include "ready_clocks.hpp"
#include "ready_panel_delta.hpp"
#include "ready_page_art.hpp"
#include "ready_rep_face_assets.hpp"
#include "ready_indicator_art.hpp"
#include "ready_battery_art.hpp"
#include "ready_custom_face.hpp"
#include "ready_custom_heads.hpp"
#include "ready_battery_state.hpp"
#include "ready_reps.hpp"
#include "ready_settings_assets.hpp"
#include "ready_workout_art.hpp"
#include "balor_assets.hpp"
#include "balor_picker.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>

// Arduino_GFX and ReadyLinkStatus are provided by panel.hpp and ready_link.hpp.
namespace ready_face {

constexpr uint32_t background = 0x181b19;
constexpr uint32_t white = 0xf3f4ed;
constexpr uint32_t muted = 0xb1b8b1;
constexpr int width = 360;
constexpr int stripeHeight = 6;

enum class Page { Ready, Timer, Stopwatch, Settings, LedPicker, ModePicker, ModeVisibility,
                  PerRepEditor, EccentricEditor, SettingEditor, Summary, Bluetooth, FirmwareVersion, Training, VoiceOptions, MachineDiagnostics, ClockVisibility, Speaker, CustomColor };
enum class Action {
    None, OpenBluetooth, BluetoothPrevious, BluetoothNext, BluetoothChoose, BluetoothBack, RetryStop, OpenSettings, OpenPicker, Back, Apply, ToggleComplications, ToggleSteps,
    OpenModePicker, OpenModeVisibility, ToggleMode, OpenPerRep, OpenEccentric,
    SelectSetting, PreviousSetting, NextSetting, DismissOverlay, ToggleEditor, TestVibration, ToggleClockPage,
    SpeakerPair, SpeakerDisconnect,  // RC36
    OpenCustom, CustomSteady, CustomRotating, CustomFirst, CustomSecond, CustomThird  // V1.1
};

struct Extras {
    ready_fault::Record fault;
    ready_clocks::View clock;
    int clockMask = ready_menu::allClocks;
    int clockCursor = 0;
    bool timerFavorites = true;
    const char* speakerStatus = nullptr;  // RC36: Speaker page.
    int speakerVolume = 60;
    ready_fault::Temperatures temps;  // RC35: Machine diagnostics.
    int stopAtRep = 0;           // RC35: Stop at top target shown under the rep number; 0 = hidden.  // RC35: third row of the clock pages editor.
    const char* labels[3]{};
    const char* values[3]{};
    const char* menuHint = "";
    const char* bluetoothTitle = "";
    const char* bluetoothTrainer = "";
    const char* bluetoothDetail = "";
    bool inspectConnection = false;
    const char* editorTitle = "";
    const char* editorValue = "";
    const char* editorHint = "";
    const char* summaryTitle = "";
    const char* summaryDetail = "";
    const char* restInterruption = nullptr;
    uint32_t workingReps = 0;
    int remainingSeconds = 0;
    int dialValue = -1;
    int dialMin = 0, dialMax = ready_menu::maxReminder;
    bool countdownEditor = false;
    bool stallEditor = false;
    int stallSeconds = ready_workout::phoenixStallSeconds;
    bool metric = false;
    bool weightGauge = true;
    bool twoOverlays = false;
    bool repCue = false;
    uint32_t restRemainingMs = 0, restTotalMs = 0;  // RC33: rest countdown on the Summary rim.
    bool restPulse = false;          // RC33: rest just finished.
    const char* summaryReps = nullptr;   // RC33: "working reps · +2 not counted (short)"
    const char* summaryStats = nullptr;  // RC33: "Range 94% · L 52 / R 48"
    const char* summarySpeed = nullptr;  // RC33: "Speed −18%"
    bool summarySpeedWarn = false;
    const char* summaryWeight = nullptr; // RC33: "Full weight by rep 3"
    bool targetCue = false;
    bool stallFlash = false;
    bool editorToggle = false;
    bool editorOn = false;
    bool hapticEditor = false;
    const custom_color::Editor* customEditor = nullptr;  // V1.1: the custom color screens.
    const custom_color::Choice* customEntry = nullptr;   // The LED color list is on Custom.
    bool balorArt = true;            // V1: always on; Fiendish Theme decides (Balor images setting removed).
};
constexpr int modeSplit = 186;

// RC37: Balor (mode ID 5, formerly TUT Beast) artwork. The full-colour pose is
// only on the mode picker; the tinted head emblem marks the mode on Ready and
// during sets. V1: the art belongs to Fiendish Theme's Balor Mode, so TUT Beast Mode
// with the theme off is plain text. Settings → Balor images turns it off with the theme on.
inline bool balorShown(const ready_modes::View& modes, bool art) {
    return art && ready_modes::fiendishTheme() && modes.selected == ready_modes::kTutBeast;
}
inline bool balorPicker(Page page, const ready_modes::View& modes, bool art) {
    return art && ready_modes::fiendishTheme() && page == Page::ModePicker && modes.cursor == ready_modes::kTutBeast;
}
// Balor picker face (picker correction): the supplied poster artwork already
// holds the pose, the Balor title and the Back / Apply lettering. Connection
// state and battery move to one live footer below the buttons.
constexpr int balorFooterY = 323;

inline Action modeOption(const ready_modes::View& modes) {
    if (modes.selected == ready_modes::kEcho) return Action::OpenEccentric;
    return modes.supportsPerRep() ? Action::OpenPerRep : Action::None;
}

inline int clockBit(Page p) {
    return p == Page::Timer ? ready_menu::timerBit : p == Page::Stopwatch ? ready_menu::stopwatchBit : 0;
}

inline bool clockPage(Page p) { return p == Page::Timer || p == Page::Stopwatch; }

inline bool isValueEditor(Page page) {
    return page == Page::PerRepEditor || page == Page::EccentricEditor;
}

inline bool isMenuPage(Page page) {
    return page == Page::Training || page == Page::Settings || page == Page::VoiceOptions;
}

enum class Readout { Target, Countdown, Warmup, Reps, Message };

inline Readout readout(const ready_reps::View& reps) {
    using ready_reps::Phase;
    if (reps.returningToDeck()) return Readout::Target;
    if (reps.phase == Phase::Countdown) return reps.setupSeconds ? Readout::Countdown : Readout::Message;
    if (reps.phase != Phase::Active && reps.phase != Phase::Idle) return Readout::Message;
    if (reps.phase == Phase::Active || reps.source == ready_reps::Source::Motion) {
        const bool calibrated = reps.source == ready_reps::Source::Trainer &&
                                reps.warmupTarget && reps.warmup >= reps.warmupTarget;
        return reps.working || calibrated ? Readout::Reps : Readout::Warmup;
    }
    return Readout::Target;
}

inline bool showRetryAtHome(ready_reps::DeckStatus status) {
    using ready_reps::DeckStatus;
    return status == DeckStatus::ReturnHandles || status == DeckStatus::Tension ||
           status == DeckStatus::Telemetry;
}

inline const ready_art::Mask* readyHint(const ready_modes::View& modes, double pounds) {
    using namespace ready_workout_art;
    using ready_modes::LoadSetup;
    switch (modes.loadSetup(pounds)) {
        case LoadSetup::InvalidProgression:
        case LoadSetup::InvalidEchoOptions:
        case LoadSetup::Unsupported: return &unsupported;
        case LoadSetup::FirstOldSchool:
        case LoadSetup::BelowMinimum: return nullptr; // These messages use the selected weight unit.
        case LoadSetup::TestWeight: return &testWeight;
        case LoadSetup::TestWeightPerRep: return &testWeightPerRep;
        case LoadSetup::EchoOptions: return &echoOptions;
        case LoadSetup::PerRepOff: return &perRepOff;
        case LoadSetup::Ready: break;
    }
    return nullptr;
}

inline Action actionAt(int x, int y, Page page, const ready_modes::View& modes,
                       const ready_reps::View& reps = {}, const Extras& ui = {}) {
    if (balorPicker(page, modes, ui.balorArt)) {
        // RC37: generous invisible areas around the painted labels; the
        // Bluetooth target moves to the footer. The portrait has no action.
        if (x >= 100 && x <= 260 && y >= 312 && y <= 338) return Action::OpenBluetooth;
        if (y >= 272 && y <= 311) {
            if (x >= 75 && x <= 169) return Action::Back;
            if (x >= 186 && x <= 285) return Action::Apply;
        }
        return Action::None;
    }
    if (x >= 74 && x <= 286 && y >= 38 && y <= 78) return Action::OpenBluetooth;
    switch (page) {
    case Page::Ready: {
        const bool returning = reps.returningToDeck();
        if (returning && showRetryAtHome(reps.deckStatus) &&
            x >= 113 && x <= 247 && y >= 271 && y <= 311) return Action::RetryStop;
        if (reps.source != ready_reps::Source::Idle && !returning) {
            if (reps.phase != ready_reps::Phase::Stopping && x >= 90 && x <= 270 && y >= 265 && y <= 315)
                return Action::Back;
            break;
        }
        const bool withOption = modes.showComplications && modeOption(modes) != Action::None;
        if (withOption && y >= 77 && y <= 120 && x >= 48 && x <= 312)
            return x < modeSplit ? Action::OpenModePicker : modeOption(modes);
        if (!withOption && x >= 55 && x <= 305 && y >= 79 && y <= 123) return Action::OpenModePicker;
        if (!modes.showComplications && !returning && !reps.bootStopPending &&
            x >= 98 && x <= 262 && y >= 274 && y <= 306) return modeOption(modes);
        break;
    }
    case Page::Timer:
    case Page::Stopwatch:
        break; // Clock buttons depend on the displayed state.
    case Page::Speaker:
        if (y >= 212 && y <= 256 && x >= 52 && x < 176) return Action::SpeakerPair;
        if (y >= 212 && y <= 256 && x >= 184 && x <= 308) return Action::SpeakerDisconnect;
        [[fallthrough]];
    case Page::FirmwareVersion:
    case Page::MachineDiagnostics:
        if (x >= 103 && x <= 257 && y >= 265 && y <= 305) return Action::Back;
        break;
    case Page::Bluetooth:
        if (x >= 54 && x <= 306 && y >= 122 && y <= 246) {
            if (y < 161) return Action::BluetoothPrevious;
            return y <= 207 ? Action::BluetoothChoose : Action::BluetoothNext;
        }
        if (x >= 116 && x <= 244 && y >= 286 && y <= 324) return Action::BluetoothBack;
        break;
    case Page::VoiceOptions:
        if (x >= 119 && x <= 241 && y >= 268 && y <= 313) return Action::Back;
        // The three submenu rows use the same dial/touch controls as Training.
        [[fallthrough]];
    case Page::Training:
    case Page::Settings:
        if (x >= 48 && x <= 312 && y >= 120 && y <= 252) {
            if (y < 162) return Action::PreviousSetting;
            if (y <= 209) return Action::SelectSetting;
            return Action::NextSetting;
        }
        break;
    case Page::Summary:
        if (x >= 125 && x <= 235 && y >= 259 && y <= 303) return Action::DismissOverlay;
        break;
    case Page::SettingEditor:
        if (ui.hapticEditor && x >= 124 && x <= 236 && y >= 198 && y <= 238)
            return Action::TestVibration;
        if (ui.editorToggle && x >= 124 && x <= 236 && y >= 198 && y <= 238)
            return Action::ToggleEditor;
        if (y >= 239 && y <= 296) {
            if (x >= 58 && x <= 175) return Action::Back;
            if (x >= 185 && x <= 302) return Action::Apply;
        }
        break;
    case Page::CustomColor:
        if (ui.customEditor && ui.customEditor->step == custom_color::Step::Kind && y >= 120 && y <= 215) {
            if (x >= 56 && x <= 176) return Action::CustomSteady;
            if (x >= 184 && x <= 304) return Action::CustomRotating;
        }
        if (ui.customEditor && ui.customEditor->step == custom_color::Step::Preview && y >= 118 && y <= 202 && x >= 60 && x < 300)
            return x < 140 ? Action::CustomFirst : x < 220 ? Action::CustomSecond : Action::CustomThird;
        if (y >= 239 && y <= 296) {
            if (x >= 58 && x <= 175) return Action::Back;
            if (x >= 185 && x <= 302) return Action::Apply;
        }
        break;
    case Page::LedPicker:
        if (ui.customEntry && x >= 80 && x <= 296 && y >= 138 && y <= 200) return Action::OpenCustom;
        [[fallthrough]];
    case Page::ModePicker:
    case Page::ModeVisibility:
    case Page::ClockVisibility:
    case Page::PerRepEditor:
    case Page::EccentricEditor:
        if (y >= 239 && y <= 296) {
            if (x >= 58 && x <= 175) return Action::Back;
            if (x >= 185 && x <= 302) {
                if (page == Page::ClockVisibility) return Action::ToggleClockPage;
                return page == Page::ModeVisibility ? Action::ToggleMode : Action::Apply;
            }
        }
        break;
    }
    return Action::None;
}

inline uint16_t rgb565(uint32_t rgb) {
    return static_cast<uint16_t>(((rgb >> 8) & 0xf800) | ((rgb >> 5) & 0x07e0) | ((rgb >> 3) & 0x001f));
}

struct Palette {
    uint16_t shades[16];
    explicit Palette(uint32_t color = background, uint32_t under = background) {
        for (int i = 0; i < 16; ++i) {
            uint32_t mixed = 0;
            for (int shift = 0; shift <= 16; shift += 8) {
                const int bg = (under >> shift) & 255;
                const int fg = (color >> shift) & 255;
                mixed |= static_cast<uint32_t>((bg * (15-i) + fg * i + 7) / 15) << shift;
            }
            shades[i] = rgb565(mixed);
        }
    }
};

struct Layer {
    const ready_art::Mask* mask;
    const uint8_t* pixels;
    int x;
    int y;
    const Palette* ink;
    int cropLeft = 0, cropRight = 0;
};

inline Layer place(const ready_art::Mask& mask, const uint8_t* pixels,
                   int centerX, int top, const Palette& ink) {
    return {&mask, pixels + mask.offset, centerX - static_cast<int>(mask.width) / 2, top, &ink};
}

enum class Rim { Unset, Off, Scheme };
static Rim rim = Rim::Unset;
static uint32_t rgb[3] = {};
static Palette rimInk[3], litRimInk[3];
static bool cueRim = false;
static bool stallRim = false;
constexpr int gaugeTickCount = 22;
static int weightGaugeTicks = -1; // Hidden outside of weight selection.
static std::string lastName;
static int lastPage = -1;
static double lastTarget = -1;
static bool lastMetric = false;
static int lastStatus = -1;
static int lastBatteryLevel = -1;
static bool lastQuickSteps = false;
static ready_modes::View lastModes;
static ready_reps::View lastReps;
static const ready_art::Mask* lastFeedback = nullptr;

static bool paintingClock = false;
inline const Palette& clockAccent() {
    static const Palette neutral(0xe2e5dd);
    for (int i=0;rim==Rim::Scheme && i<3;++i) if (rgb[i]) return rimInk[i];
    return neutral;
}

// RC32: Timer countdown ring (brought back from RC25, Timer only). Integer
// ray tests keep the clock face free of per-pixel trigonometry.
struct ClockRay { int x, y; };
inline ClockRay clockRay(int step) {
    constexpr int quarter = ready_clocks::ringSteps / 4;
    static const auto sine = [] {
        std::array<int16_t, quarter + 1> values{};
        for (int i = 0; i <= quarter; ++i)
            values[i] = int16_t(std::lround(1024 * std::sin(i * 1.5707963267948966 / quarter)));
        return values;
    }();
    step = (step + ready_clocks::ringSteps) % ready_clocks::ringSteps;
    const int offset = step % quarter;
    const int a = sine[offset], b = sine[quarter - offset];
    switch (step / quarter) {
        case 0: return {a, -b};
        case 1: return {b, a};
        case 2: return {-a, b};
        default: return {-b, -a};
    }
}
// RC33: one arc renderer for the Timer ring, the set screen's range-of-motion
// arc with its rep flash, and the rest countdown. Steps run clockwise from
// 12 o'clock, 720 to a full circle.
// RC34: the Timer's circling light is gone, the Stopwatch has a ring too, and
// every rim pixel's step and edge shade come from a table built once, so a
// ring update costs a lookup per pixel instead of ray arithmetic.
struct ArcRim {
    bool on = false;
    int lit = 0;           // Lit from 0 to here.
    uint32_t litRgb = 0;   // 0 = the LED accent.
    int tick = -1;         // White mark (where reps count).
    bool flash = false;    // Whole ring bright (rep flash, rest finished).
    bool operator==(const ArcRim& o) const {
        return on == o.on && lit == o.lit && litRgb == o.litRgb && tick == o.tick && flash == o.flash;
    }
    bool operator!=(const ArcRim& o) const { return !(*this == o); }
};
static ArcRim arc;

// RC34: the lit part uses the LED colour (or amber/red on the set screen); the
// unlit track is the same colour at 20 percent instead of a charcoal grey.
static Palette arcLitInk, arcTrackInk;
static uint32_t arcInkRgb = 0xffffffffu;
inline void prepareArcInk() {
    uint32_t want = arc.litRgb;
    if (!want) {
        want = 0xe2e5dd;
        for (int i = 0; rim == Rim::Scheme && i < 3; ++i) if (rgb[i]) { want = rgb[i]; break; }
    }
    if (want == arcInkRgb) return;
    arcInkRgb = want;
    arcLitInk = Palette(want);
    // The track is the same colour at about 20 percent over the background.
    uint32_t dim = 0;
    for (int shift = 0; shift <= 16; shift += 8) {
        const int bg = (background >> shift) & 255, fg = (want >> shift) & 255;
        dim |= uint32_t((bg * 78 + fg * 22 + 50) / 100) << shift;
    }
    arcTrackInk = Palette(dim);
}

// Each third uses one of the trainer's three LED channels. A black channel
// leaves its arc dark. The thin neutral first-run guide disappears for None.
inline uint16_t rimPixel(int dx, int dy) {
    const int squared = dx*dx + dy*dy;
    if (stallRim) {
        static const Palette red(0xff514d);
        constexpr int inside = 320*320, outside = 335*335;
        if (squared > inside && squared < outside)
            return red.shades[std::min(15,std::min(squared-inside,outside-squared)/80)];
    } else if (cueRim && rim != Rim::Scheme) {
        static const Palette pulse(0xb8dcce);
        constexpr int inside = 322*322, outside = 334*334;
        if (squared > inside && squared < outside)
            return pulse.shades[std::min(15,std::min(squared-inside,outside-squared)/80)];
    } else if (rim == Rim::Unset) {
        static const Palette guide(0x626761);
        constexpr int inside = 327*327, outside = 332*332;
        if (squared > inside && squared < outside)
            return guide.shades[std::min(15,std::min(squared-inside,outside-squared)/75)];
    } else if (rim == Rim::Scheme) {
        constexpr int inside = 322*322, outside = 334*334;
        if (squared > inside && squared < outside) {
            const int absX = dx < 0 ? -dx : dx;
            const int channel = dy < 0 && absX*1000 <= -dy*1732 ? 0 : (dx >= 0 ? 1 : 2);
            return (cueRim ? litRimInk[channel] : rimInk[channel]).shades[std::min(15,std::min(squared-inside,outside-squared)/80)];
        }
    }
    return rgb565(background);
}

struct GaugeTick {
    int x, y;           // Center of the small bounding box to repaint.
    int rayX, rayY;     // Radial unit vector in 1/256 units.
    int channel;
};

constexpr int tickRadius = 150, tickBoxRadius = 10;
inline const GaugeTick* gaugeTicks() {
    static const auto ticks = [] {
        std::array<GaugeTick, gaugeTickCount> result{};
        for (int i = 0; i < gaugeTickCount; ++i) {
            const double angle = (-135.0 + 270.0 * i / (gaugeTickCount - 1)) * 0.0174532925199433;
            const double x = std::sin(angle), y = -std::cos(angle);
            result[i] = {
                int(std::lround(179.5 + tickRadius * x)), int(std::lround(179.5 + tickRadius * y)),
                int(std::lround(256 * x)), int(std::lround(256 * y)),
                y < 0 && std::abs(x) <= -y*1.732051 ? 0 : (x >= 0 ? 1 : 2)
            };
        }
        return result;
    }();
    return ticks.data();
}

inline void paintWeightTicks(uint16_t* output, int x, int end, int row) {
    static const Palette track(0x55595a), neutral(0xd8dbd9);
    const GaugeTick* ticks = gaugeTicks();
    for (int i = 0; i < gaugeTickCount; ++i) {
        const auto& tick = ticks[i];
        if (std::abs(row-tick.y) > tickBoxRadius) continue;
        // Schemes can have dark channels. Use another selected LED color for
        // those ticks, and a light neutral when the trainer LEDs are off.
        const int lit = rgb[tick.channel] ? tick.channel : (rgb[0] ? 0 : (rgb[1] ? 1 : 2));
        const Palette& ink = i >= weightGaugeTicks ? track :
                             (rim == Rim::Scheme && rgb[lit] ? rimInk[lit] : neutral);
        const int right = std::min(end, tick.x+tickBoxRadius+1);
        for (int col = std::max(x,tick.x-tickBoxRadius); col < right; ++col) {
            const int dx = 2*col-359, dy = 2*row-359;
            const int radial = std::abs(dx*tick.rayX + dy*tick.rayY - 512*tickRadius);
            const int cross = std::abs(dx*tick.rayY - dy*tick.rayX);
            // Each 16 x 6 px mark has a one-pixel antialiased edge.
            const int alpha = std::min(512*8+256-radial, 512*3+256-cross);
            if (alpha > 0) output[col-x] = ink.shades[std::min(15,alpha/32)];
        }
    }
}

// RC33: left/right effort bars beside the rep number during a set.
static int barLeft = -1, barRight = -1;
constexpr int barTop = 126, barHeight = 80, barWidth = 6, barLeftX = 58, barRightX = 296;
inline void paintBars(uint16_t* output, int x, int end, int row) {
    if ((barLeft < 0 && barRight < 0) || row < barTop || row >= barTop + barHeight) return;
    for (int side = 0; side < 2; ++side) {
        const int value = side ? barRight : barLeft;
        if (value < 0) continue;
        const int left = side ? barRightX : barLeftX;
        const int filledFrom = barTop + barHeight - value * barHeight / 100;
        const uint16_t color = row >= filledFrom ? arcLitInk.shades[15] : arcTrackInk.shades[15];
        for (int col = std::max(x, left); col < std::min(end, left + barWidth); ++col) output[col - x] = color;
    }
}

// The panel's outermost possible rim is a narrow annulus. Skip the broad
// background that was already filled in the stripe buffer. One half-row
// range suffices for both sides and both halves of the display.
struct RimSpan { uint8_t first, end; };

inline const std::array<RimSpan, width/2>& rimSpans() {
    static const auto spans = [] {
        std::array<RimSpan, width/2> result{};
        for (int row = 0; row < width/2; ++row) {
            const int dy = 2*row-(width-1);
            int first = 0, end = 0;
            for (int col = 0; col < width/2; ++col) {
                const int dx = 2*col-(width-1), radius2 = dx*dx+dy*dy;
                if (radius2 <= 320*320) break;
                if (radius2 >= 335*335) { first = end = col+1; continue; }
                end = col+1;
            }
            result[row] = {static_cast<uint8_t>(first),static_cast<uint8_t>(end)};
        }
        return result;
    }();
    return spans;
}

// RC34: rim pixels in display order. For each row, the left span then the
// right span of rimSpans(). Each cell packs the step clockwise from 12 o'clock
// (0..719, low 10 bits) and the antialiased edge shade (high 4 bits).
struct RimTable {
    uint16_t* cells = nullptr;
    uint16_t rowStart[width + 1] = {};
    uint16_t rowFirstStep[width][2] = {}, rowLastStep[width][2] = {};
};
inline const RimTable& rimTable() {
    static RimTable table;
    if (table.cells) return table;
    int total = 0;
    for (int row = 0; row < width; ++row) {
        const auto span = rimSpans()[std::min(row,width-1-row)];
        table.rowStart[row] = uint16_t(total);
        total += 2 * (span.end - span.first);
    }
    table.rowStart[width] = uint16_t(total);
#ifdef ARDUINO_ARCH_ESP32
    table.cells = static_cast<uint16_t*>(heap_caps_malloc(total * sizeof(uint16_t), MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT));
    if (!table.cells) table.cells = static_cast<uint16_t*>(heap_caps_malloc(total * sizeof(uint16_t), MALLOC_CAP_8BIT));
#else
    table.cells = new uint16_t[total];
#endif
    constexpr int inside = 320*320, outside = 335*335;
    constexpr int circle = ready_clocks::ringSteps;
    for (int row = 0; row < width; ++row) {
        const auto span = rimSpans()[std::min(row,width-1-row)];
        const int dy = 2*row-(width-1);
        int index = table.rowStart[row];
        for (int pass = 0; pass < 2; ++pass) {
            const int first = pass ? width-span.end : span.first;
            const int end = pass ? width-span.first : span.end;
            for (int col = first; col < end; ++col, ++index) {
                const int dx = 2*col-(width-1), squared = dx*dx+dy*dy;
                const int edge = std::max(0, std::min(15, std::min(squared-inside, outside-squared)/85));
                double turn = std::atan2(double(dx), double(-dy)) / (2 * 3.14159265358979);
                if (turn < 0) turn += 1;
                const int step = std::min(circle-1, int(turn * circle));
                table.cells[index] = uint16_t(step | (edge << 10));
                if (col == first) table.rowFirstStep[row][pass] = uint16_t(step);
                table.rowLastStep[row][pass] = uint16_t(step);
            }
        }
    }
    return table;
}

// RC34: arc pixels for one row from the table. Only called while arc.on.
// Turned: the row is on tilted glass, tiltedArcStart steps clockwise of the picture.
static int tiltedArcStart = 0;
template <bool Turned = false>
inline void arcRow(uint16_t* output, int x, int end, int row) {
    static const Palette white(0xffffff);
    const auto& table = rimTable();
    const auto span = rimSpans()[std::min(row,width-1-row)];
    const int length = span.end - span.first;
    const uint16_t* cells = table.cells + table.rowStart[row];
    const int lit = arc.flash ? ready_clocks::ringSteps : arc.lit, tick = arc.tick;
    constexpr int circle = ready_clocks::ringSteps;
    for (int pass = 0; pass < 2; ++pass) {
        const int first = pass ? width-span.end : span.first;
        const int last = pass ? width-span.first : span.end;
        const uint16_t* c = cells + (pass ? length : 0) - first;
        for (int col = std::max(x,first); col < std::min(end,last); ++col) {
            const int cell = c[col], edge = cell >> 10;
            int step = cell & 1023;
            if (Turned && (step -= tiltedArcStart) < 0) step += circle;
            uint16_t color;
            if (tick >= 0) {
                int d = step - tick; if (d < 0) d = -d; if (d > circle/2) d = circle - d;
                if (d <= 1) { output[col-x] = white.shades[edge]; continue; }
            }
            color = step < lit ? arcLitInk.shades[edge] : arcTrackInk.shades[edge];
            output[col-x] = color;
        }
    }
}

// The rim pixels of one row inside [x, end), arc or LED rim.
inline void rimRow(uint16_t* output, int x, int end, int row) {
    if (arc.on && !stallRim) { arcRow(output,x,end,row); return; }
    const int dy = 2*row-359;
    const auto span = rimSpans()[std::min(row,width-1-row)];
    for (int pass = 0; pass < 2; ++pass) {
        const int first = pass ? width-span.end : span.first;
        const int last = pass ? width-span.first : span.end;
        for (int col = std::max(x,first); col < std::min(end,last); ++col)
            output[col-x] = rimPixel(2*col-359,dy);
    }
}

constexpr int transferCapacity = width * stripeHeight * 2;
static uint16_t transferPixels[transferCapacity];

// RC37: the Balor picker poster, an indexed-colour span drawn over the rim
// and beneath the dynamic footer. Chosen once per draw; every other face
// skips it after one flag check.
static bool balorPosterOn = false;

inline void paint(Arduino_GFX& display, int x, int y, int w, int h,
                  const Layer* layers, int count, bool includesRim) {
    auto& pixels = transferPixels;
    // A narrow clock update can fit many rows in the existing transfer buffer.
    const int rowsPerStripe = paintingClock ? int(sizeof(pixels)/sizeof(pixels[0])) / w : stripeHeight;
    for (int top = y; top < y+h; top += rowsPerStripe) {
        const int rows = std::min(rowsPerStripe, y+h-top);
        std::fill_n(pixels, w*rows, rgb565(background));
        for (int line = 0; line < rows; ++line) {
            const int row = top+line;
            uint16_t* output = pixels+line*w;
            if (includesRim) {
                if (!custom_face::scene.ring) rimRow(output,x,x+w,row);
                if (weightGaugeTicks >= 0) paintWeightTicks(output,x,x+w,row);
            }
            custom_face::row(output,x,x+w,row,includesRim);  // V1.1: empty on other pages.
            paintBars(output,x,x+w,row);
            if (balorPosterOn) {
                balor_picker::blitRow(output,x,row,w);
                balor_picker::blitTitleRow(output,x,row,w);
            }
            for (int k = 0; k < count; ++k) {
                const Layer& layer = layers[k];
                const auto& mask = *layer.mask;
                const int sy = row-layer.y;
                if (sy < 0 || sy >= mask.height) continue;
                const uint8_t* source = layer.pixels + sy*((mask.width+1)/2);
                const int right = std::min(x+w, layer.x+static_cast<int>(mask.width)-layer.cropRight);
                for (int col = std::max(x,layer.x+layer.cropLeft); col < right; ++col) {
                    const int sx = col-layer.x;
                    const uint8_t packed = source[sx/2];
                    const uint8_t alpha = (sx & 1) ? (packed & 15) : (packed >> 4);
                    if (alpha) output[col-x] = layer.ink->shades[alpha];
                }
            }
        }
        ready_panel_delta::writeStripe(display, x, top, w, rows, pixels);
    }
}

inline const ready_art::Mask& glyph(char c) {
    const unsigned byte = static_cast<unsigned char>(c);
    return ready_led_art::glyphs[(byte>=32 && byte<=126 ? byte : '?')-32];
}

// Fit picker names by whole words where possible. Label text comes from the
// application's preset table; structural UI labels use fixed raster masks.
inline int nameLayers(const char* text, Layer* letters, int capacity,
                      int centerY = 166, bool withChevron = false) {
    static const Palette ink(white);
    constexpr int maxWidth = 260;
    struct Line { const char* start; int count; int width; };
    Line lines[2] = {};
    int lineCount = 0;
    while (*text && lineCount < 2) {
        while (*text == ' ') ++text;
        if (!*text) break;
        const char* start = text;
        const char* space = nullptr;
        int used = 0, atSpace = 0;
        while (*text && used+glyph(*text).width <= maxWidth) {
            if (*text == ' ') { space = text; atSpace = used; }
            used += glyph(*text++).width;
        }
        if (*text && space) { text = space; used = atSpace; }
        lines[lineCount++] = {start, static_cast<int>(text-start), used};
    }
    int count = 0;
    for (int i = 0; i < lineCount; ++i) {
        const auto& line = lines[i];
        int x = (width-line.width-(withChevron ? 21 : 0))/2;
        const int top = centerY - (lineCount==1 ? 17 : 32) + i*34;
        const int n = std::min(line.count,capacity-count);
        for (int j = 0; j < n; ++j) {
            const auto& mask = glyph(line.start[j]);
            letters[count++] = {&mask, ready_led_art::pixels+mask.offset, x, top, &ink};
            x += mask.width;
        }
        if (withChevron && count < capacity) {
            letters[count++] = place(ready_settings_art::next, ready_settings_art::pixels,
                                     x+15, centerY-7, ink);
        }
    }
    return count;
}

// Large glyphs fit three digits or a normal warmup fraction. Longer counts
// use progressively smaller existing glyphs so the rep number stays exact.
inline int numberLayers(const char* text, Layer* layers, bool small, int centerY,
                        const Palette& ink, bool clockDigits = false) {
    const auto length = std::strlen(text);
    if (length > 5) return nameLayers(text,layers,32,centerY);
    small = small || (!clockDigits && length > (std::strchr(text, '.') ? 4u : 3u));
    if (clockDigits) small = length > 4;
    const auto* digits = small ? ready_complication_art::digits : ready_art::digits;
    const auto* pixels = small ? ready_complication_art::pixels : ready_art::pixels;
    const int bottom = centerY+(small ? 27 : 41);
    int totalWidth = 0, count = 0;
    for (const char* p = text; *p; ++p) {
        if (*p == '.') {
            // The bottom half of the matching colon supplies a full-size decimal dot.
            static const auto lowerDot = [](ready_art::Mask mask) {
                const int skip = mask.height / 2;
                mask.offset += skip * ((mask.width + 1) / 2);
                mask.height -= skip;
                return mask;
            };
            static const auto largeDot = lowerDot(ready_page_art::colonLarge);
            static const auto smallDot = lowerDot(ready_page_art::colonSmall);
            const auto& dot = small ? smallDot : largeDot;
            layers[count++] = {&dot, ready_page_art::pixels + dot.offset, totalWidth, bottom - dot.height, &ink};
            totalWidth += dot.width;
            continue;
        }
        const bool slash = *p == '/';
        const bool colon = *p == ':';
        const auto& mask = colon ? (small ? ready_page_art::colonSmall : ready_page_art::colonLarge) : slash ? (small ? ready_rep_art::slashSmall : ready_rep_art::slashLarge) : digits[*p-'0'];
        const auto* bank = slash ? ready_rep_art::pixels : (colon ? ready_page_art::pixels : pixels);
        // Fixed clock digit positions keep the minute and colon still as the seconds tick.
        const int slot = clockDigits && !colon ? (small ? 52 : 79) : mask.width;
        layers[count++] = {&mask, bank+mask.offset, totalWidth+(slot-mask.width)/2,
                           colon ? centerY-mask.height/2 : bottom-mask.height, &ink};
        totalWidth += slot;
    }
    for (int i = 0; i < count; ++i) layers[i].x += (width-totalWidth)/2;
    return count;
}

// Center variable-width labels and numbers as a group. The spaces are part of
// the layout so labels and digits can use different type sizes and colors.
struct IndicatorLine {
    Layer* layers;
    int centerY;
    int count = 0;
    int used = 0;

    void add(const ready_art::Mask& mask, const Palette& color, int gap = 0,
             const uint8_t* pixels = ready_indicator_art::pixels) {
        used += gap;
        layers[count++] = {&mask, pixels + mask.offset,
                           used, centerY - mask.height/2, &color};
        used += mask.width;
    }

    void number(int value, bool decimal, const Palette& color, int gap) {
        char text[16];
        if (decimal) std::snprintf(text, sizeof(text), "%d.%d", value/10, value%10);
        else std::snprintf(text, sizeof(text), "%d", value);
        for (const char* p = text; *p; ++p) {
            add(ready_indicator_art::loadDigits[*p == '.' ? 10 : *p-'0'], color, gap);
            gap = 0;
        }
    }

    void units(bool metric, bool compact, const Palette& color, int gap) {
        if (!metric) {
            add(compact ? ready_indicator_art::smallUnit : ready_indicator_art::unit, color, gap);
            return;
        }
        used += gap;
        for (const char* p = "kg per cable"; *p; ++p) {
            const auto& letter = ready_page_art::small[*p - 32];
            layers[count++] = {&letter, ready_page_art::pixels + letter.offset, used,
                               centerY - letter.height / 2, &color};
            used += letter.width;
        }
    }

    int center(int x = width/2) {
        for (int i = 0; i < count; ++i) layers[i].x += x - used/2;
        return count;
    }
};

// V1.1 Slant battery: a white outline with one to four slanted bars, a red
// outline when empty, and USB with a yellow bolt on USB power.
inline int batteryLayers(int level, Layer* layers, int centerX, int top, const ready_battery_art::Set& art) {
    using ready_battery_art::pixels;
    static const Palette green(0x71ddb1), yellow(0xf4c45e), red(0xff5a52), white(0xf1f4ea), neutral(muted);
    const bool usb = level == ready_battery::external;
    layers[0] = place(art.outline,pixels,centerX,top,level == 0 ? red : usb || ready_battery::isLevel(level) ? white : neutral);
    if (usb) {
        layers[1] = place(art.usb,pixels,centerX,top,white);
        layers[2] = place(art.bolt,pixels,centerX,top,yellow);
        return 3;
    }
    if (level < 1 || !ready_battery::isLevel(level)) return 1;
    layers[1] = place(art.bars[level-1],pixels,centerX,top,level == 1 ? yellow : green);
    return 2;
}

inline bool showsLoad(const ready_reps::View& reps) {
    return reps.source == ready_reps::Source::Trainer && reps.phase == ready_reps::Phase::Active &&
           readout(reps) == Readout::Reps;
}

// Small variable-width type keeps changing values legible on the 360 px panel.
inline unsigned nextGlyph(const char*& text) {
    const unsigned first = static_cast<unsigned char>(*text++);
    if (first >= 32 && first <= 126) return first - 32;
    if (first == 0xc2 && *text) {
        const unsigned second = static_cast<unsigned char>(*text++);
        if (second == 0xb7) return 95; // middle dot
        if (second == 0xb1) return 96; // plus-minus
    } else if (first == 0xe2 && text[0] && text[1]) {
        const unsigned middle = static_cast<unsigned char>(*text++);
        const unsigned last = static_cast<unsigned char>(*text++);
        if (middle == 0x88 && last == 0x92) return 97;
        if (middle == 0x80 && last == 0x94) return 98;
        if (middle == 0x80 && last == 0xa6) return 99;
    }
    return '?' - 32;
}

struct TextRun {
    const char* end;
    int width;
};

inline TextRun fitLine(const char* text, bool bold, int limit, bool wordWrap = false) {
    const auto* font = bold ? ready_page_art::bold : ready_page_art::small;
    TextRun run{text,0}, lastSpace{text,0};
    while (*run.end) {
        const char* next = run.end;
        const int advance = font[nextGlyph(next)].width;
        if (run.width + advance > limit)
            return wordWrap && lastSpace.end != text ? lastSpace : run;
        if (*run.end == ' ') lastSpace = run;
        run = {next,run.width+advance};
    }
    return run;
}

inline int putRun(Layer* layers, const char* start, const TextRun& run, int x, int centerY,
                  bool bold, const Palette& color) {
    const auto* font = bold ? ready_page_art::bold : ready_page_art::small;
    int n=0;
    while (start < run.end) {
        const auto& g = font[nextGlyph(start)];
        layers[n++] = {&g,ready_page_art::pixels+g.offset,x,centerY-g.height/2,&color};
        x += g.width;
    }
    return n;
}

inline int centeredText(Layer* layers, const char* text, int x, int centerY,
                        int limit, bool bold, const Palette& color) {
    if (!text) return 0;
    const auto run = fitLine(text,bold,limit);
    return putRun(layers,text,run,x-run.width/2,centerY,bold,color);
}

// RC33: what the set-screen caption says instead of the usual second line.
inline const char* insightCaption(const ready_insight::View& iv) {
    if (iv.shortRep) return "not counted: go higher";
    if (iv.slowing) return "slowing: near failure";
    return nullptr;
}

inline int loadLayers(const ready_load::View& load, const ready_modes::View& modes, double targetLb,
                      Layer* layers, bool metric, const ready_insight::View& iv = {}) {
    using namespace ready_indicator_art;
    static const Palette white_(white), secondary(muted), reached(0x71ddb1), loading(0xf4c45e),
                         amber(0xf4a640), red(0xff6a63);
    // RC33: while the trainer is still ramping up, the live weight is yellow.
    const Palette& ink = iv.ramping ? loading : white_;
    const bool echo = modes.selected == ready_modes::kEcho;
    const bool tut = modes.selected == ready_modes::kTut || modes.selected == ready_modes::kTutBeast;
    const bool progressing = modes.perRepKg() != 0;
    const int liveWeight = load.currentTenths(metric);
    const bool available = liveWeight >= 0;
    int n = 0;
    if (tut && progressing) {
        // Preserve TUT's rep result on the second line. The machine does not
        // report a confirmed new target for each progression/regression step.
        char current[16] = "—", start[16], line[64];
        if (available) std::snprintf(current,sizeof(current),"%d.%d",liveWeight/10,liveWeight%10);
        ready_weight::formatTarget(start,sizeof(start),targetLb,metric);
        std::snprintf(line,sizeof(line),"Live %s / Start %s %s",current,start,ready_weight::unit(metric));
        n = centeredText(layers,line,180,235,282,true,ink);
    } else {
        IndicatorLine current{layers,235};
        if (echo && !available) current.add(noLoad,secondary);
        else {
            current.add(live,secondary);
            if (available) current.number(liveWeight,true,ink,7);
            else current.add(unknown,secondary,7);
            if (!echo) {
                current.add(slash,secondary,6);
                const int target = ready_weight::tenths(targetLb, metric);
                current.number(target % 10 ? target : target / 10, target % 10 != 0, ink, 5);
            }
            current.units(metric,false,secondary,6);
        }
        n = current.center();
    }

    if (const char* caption = insightCaption(iv))
        return n + centeredText(layers+n,caption,180,257,282,true,iv.shortRep ? amber : red);
    if (echo) {
        const int peakWeight = metric ? load.peakTenthsKg : load.peakTenthsLb;
        char detail[44] = "vs set peak · —";
        if (peakWeight >= 0)
            std::snprintf(detail,sizeof(detail),"vs set peak · %d.%d %s",peakWeight/10,peakWeight%10,ready_weight::unit(metric));
        return n + centeredText(layers+n,detail,180,257,282,false,secondary);
    }
    if (!tut) {
        return n + centeredText(layers+n,progressing ? "vs starting weight" : "vs selected weight",
                                180,257,282,false,secondary);
    }
    IndicatorLine detail{layers+n,257};
    if (load.targetReached) detail.add(thisHit,reached);
    else if (load.lastRep == ready_load::Result::Unknown)
        detail.add(available ? thisBelow : noLoad,secondary);
    if (load.lastRep != ready_load::Result::Unknown) {
        if (detail.count) detail.add(dot,secondary,6);
        const bool hit = load.lastRep == ready_load::Result::Reached;
        detail.add(hit ? lastHit : lastBelow,hit ? reached : secondary,detail.count ? 6 : 0);
    }
    return n + detail.center();
}

inline int detailText(Layer* layers, const char* text, int centerY, const Palette& color) {
    if (!text) return 0;
    const auto first=fitLine(text,false,260,true);
    const char* rest=first.end;
    while (*rest==' ') ++rest;
    int n=putRun(layers,text,first,(width-first.width)/2,centerY-(*rest ? 11 : 0),false,color);
    if (*rest) n+=centeredText(layers+n,rest,180,centerY+11,260,false,color);
    return n;
}

inline int pageDots(Layer* layers, int active, int count) {
    using namespace ready_page_art;
    static const Palette current(white), other(muted);
    const int first = width/2 - (count-1)*8;
    for (int i=0; i<count; ++i) {
        const bool selected = i == active;
        layers[i]=place(selected ? activeDot : otherDot,pixels,first+i*16,314,selected ? current : other);
    }
    return count;
}

// A swipe up reveals the page below Home. The upper stop is Stopwatch.
inline int clockPageDots(Layer* layers, Page active, int mask) {
    using namespace ready_page_art;
    if (!mask) return 0;
    static const Palette current(white), other(muted);
    const int count = 1 + int(bool(mask & ready_menu::stopwatchBit)) + int(bool(mask & ready_menu::timerBit));
    int n = 0;
    for (Page stop : {Page::Stopwatch, Page::Ready, Page::Timer}) {
        if (stop != Page::Ready && !(mask & clockBit(stop))) continue;
        const bool selected = stop == active;
        const int top = 229 - (count - 1) * 7 + 14 * n;
        layers[n++] = place(selected ? activeDot : otherDot, pixels, 303, top, selected ? current : other);
    }
    return n;
}

// Render three round favorites in the same stripe compositor as the digits.
inline Layer favoriteChip(int centerX, const Palette& ink) {
    constexpr int d=54;
    static constexpr ready_art::Mask mask{0,d,d};
    static const auto alpha=[] {
        std::array<uint8_t,d*d/2> a{};
        for (int y=0;y<d;++y) for (int x=0;x<d;++x) {
            const int dx=2*x-d+1, dy=2*y-d+1;
            const int value=std::clamp((d*d-dx*dx-dy*dy)/12,0,15);
            a[(y*d+x)/2] |= uint8_t(x%2 ? value : value<<4);
        }
        return a;
    }();
    return place(mask,alpha.data(),centerX,204,ink);
}

inline int clockPresetAt(int x,int y) {
    for (int i=0;i<3;++i) {
        const int dx=x-(110+70*i), dy=y-231;
        if (dx*dx+dy*dy<=30*30) return i;
    }
    return -1;
}

inline int clockDigits(Layer* layers, uint64_t seconds, bool timer) {
    static const Palette ink(white);
    char time[32];
    ready_clocks::formatTime(time,sizeof(time),seconds,!timer);
    return numberLayers(time,layers,false,158,ink,true);
}

inline int clockDecorations(Layer* layers, Page page, const ready_clocks::View& c) {
    using ready_clocks::State;
    static const Palette ink(white), secondary(muted), surface(0x3e4548);
    const bool timer=page==Page::Timer;
    const bool ready=c.state==State::Ready, paused=c.state==State::Paused;
    const bool running=c.state==State::Running, finished=c.state==State::Finished;
    int n=0;
    n+=centeredText(layers+n,c.voiceFeedback ? c.voiceFeedback : (timer?"Timer":"Stopwatch"),180,96,240,true,ink);
    char time[32];
    if (timer && c.showPresets) {
        for (int i=0;i<3;++i) {
            const int x=110+70*i;
            const bool selected=c.selectedPreset==i && (ready || finished);
            layers[n++]=favoriteChip(x,selected?clockAccent():surface);
            ready_clocks::formatTime(time,sizeof(time),c.presets[i],false);
            n+=centeredText(layers+n,c.justSaved==i?"Saved":time,x,231,54,false,ink);
        }
    } else if (!timer && c.topLap) {
        for (unsigned row = 0; row < ready_clocks::visibleLaps && row < c.topLap; ++row) {
            const int y = 211 + 19*int(row);
            const auto& color = row == 0 ? ink : secondary;
            char label[20], split[40];
            std::snprintf(label,sizeof(label),"Lap %u",c.topLap-row);
            const auto labelRun = fitLine(label,false,90);
            n += putRun(layers+n,label,labelRun,85,y,false,color);
            const uint64_t ms = c.lapRowsMs[row];
            ready_clocks::formatTime(time,sizeof(time),ms/1000,true);
            std::snprintf(split,sizeof(split),"%s.%02u",time,unsigned(ms/10%100));
            const auto timeRun = fitLine(split,false,195-labelRun.width);
            n += putRun(layers+n,split,timeRun,285-timeRun.width,y,false,color);
        }
    } else if (paused) n+=centeredText(layers+n,"Paused",180,222,220,false,secondary);
    const bool pair=paused || running;
    const auto button=[&](int x,const char* text,const Palette& color){
        layers[n++]=place(ready_page_art::pill,ready_page_art::pixels,x,272,color);
        n+=centeredText(layers+n,text,x,291,103,true,ink);
    };
    const char* first=finished?"Repeat":(running?(timer?"Pause":"Stop"):(paused?"Resume":"Start"));
    button(pair?115:180,first,clockAccent());
    if (pair) button(245,timer?"Stop":(paused?"Reset":(c.lapFull?"Lap full":"Lap")),secondary);
    return n;
}

inline void paintClockDigits(Arduino_GFX& display, uint64_t oldSeconds, bool timer,
                             const Layer* digits, int count) {
    Layer old[32];
    const int oldCount=clockDigits(old,oldSeconds,timer);
    int left=width, right=0, top=width, bottom=0;
    const auto include=[&](const Layer& l) {
        left=std::min(left,l.x); right=std::max(right,l.x+l.mask->width);
        top=std::min(top,l.y); bottom=std::max(bottom,l.y+l.mask->height);
    };
    for (int i=0;i<std::max(oldCount,count);++i) {
        if (i<oldCount && i<count && old[i].mask==digits[i].mask &&
            old[i].x==digits[i].x && old[i].y==digits[i].y) continue;
        if (i<oldCount) include(old[i]);
        if (i<count) include(digits[i]);
    }
    if (left<right) paint(display,left,top,right-left,bottom-top,digits,count,false);
}

// Hand the progress ring to the tilted glass, or take it back. Either change
// comes with a full repaint, because arc.on or the stall rim changed too.
static ArcRim tiltedArc;            // What the glass shows now.
static uint32_t tiltedArcInk = 0;
static bool tiltedArcShown = false;
inline void prepareTiltedArc() {
    if (!ready_tilt::tilt || !arc.on || stallRim) {
        ready_tilt::ring = {};
        tiltedArcShown = false;
        return;
    }
    constexpr int circle = ready_clocks::ringSteps;
    static_assert(circle % ready_rotation::steps == 0, "15 degrees must be a whole number of ring steps");
    tiltedArcStart = (ready_tilt::tilt * (circle / ready_rotation::steps) + circle) % circle;
    ready_tilt::ring.row = arcRow<true>;
    ready_tilt::ring.columns = [](int y, int& first, int& end) {
        const auto span = rimSpans()[std::min(y,width-1-y)];
        first = span.first;
        end = span.end;
    };
    ready_tilt::ring.background = rgb565(background);
    if (!tiltedArcShown) ready_tilt::markAll();  // The first frame brings the whole ring.
}

// Draw ring steps [start, end) of the picture onto the tilted glass.
inline void sendTiltedArc(Arduino_GFX& display, int start, int end) {
    constexpr int circle = ready_clocks::ringSteps, rows = 6;
    if (end <= start) return;
    const int length = std::min(end-start,circle);
    start = ((start+tiltedArcStart) % circle + circle) % circle;
    const auto& table = rimTable();
    const auto turn = ready_rotation::turn(ready_tilt::tilt);
    for (int top = 0; top < width; top += rows) {
        for (int pass = 0; pass < 2; ++pass) {
            int left = width, right = 0, firstRow = width, lastRow = 0;
            for (int row = top; row < top+rows; ++row) {
                const auto span = rimSpans()[std::min(row,width-1-row)];
                const int count = span.end-span.first, first = pass ? width-span.end : span.first;
                if (count <= 0) continue;
                const int a = table.rowFirstStep[row][pass], b = table.rowLastStep[row][pass];
                const int low = std::min(a,b), high = std::max(a,b);
                if (!((high >= start && low < start+length) || low+circle < start+length)) continue;
                const uint16_t* cells = table.cells+table.rowStart[row]+(pass ? count : 0);
                const auto hit = [&](int i) { return ((cells[i] & 1023)-start+circle) % circle < length; };
                int i = 0, j = count;
                while (i < j && !hit(i)) ++i;
                while (j > i && !hit(j-1)) --j;
                if (i == j) continue;
                left = std::min(left,first+i); right = std::max(right,first+j);
                firstRow = std::min(firstRow,row); lastRow = row+1;
            }
            if (left < right)
                ready_tilt::sendWindow(display,transferPixels,left,firstRow,right-left,lastRow-firstRow,turn);
        }
    }
}

// Draw what changed on the ring since it was last on the glass.
inline void updateTiltedArc(Arduino_GFX& display) {
    if (!ready_tilt::ring.row) return;
    const auto before = tiltedArc;
    if (!tiltedArcShown) {
        // Already sent with the rest of the picture.
    } else if (before.flash != arc.flash || tiltedArcInk != arcInkRgb) {
        sendTiltedArc(display,0,ready_clocks::ringSteps);
    } else {
        if (!arc.flash) sendTiltedArc(display,std::min(before.lit,arc.lit),std::max(before.lit,arc.lit));
        if (before.tick != arc.tick) {
            if (before.tick >= 0) sendTiltedArc(display,before.tick-1,before.tick+2);
            if (arc.tick >= 0) sendTiltedArc(display,arc.tick-1,arc.tick+2);
        }
    }
    tiltedArc = arc;
    tiltedArcInk = arcInkRgb;
    tiltedArcShown = true;
}

// RC32: repaint only the slice of rim between the old and new ring positions.
// RC34: with the PSRAM shadow, write just the rim pixels whose steps fall in
// [start, end), one short row segment at a time. Nothing else is composed, and
// the shadow diff sends only pixels that changed. Without a shadow it falls
// back to small boxes along the ring.
inline void paintClockArc(Arduino_GFX& display, int start, int end,
                          const Layer* layers, int count) {
    if (ready_tilt::ring.row) return;  // updateTiltedArc draws it.
    constexpr int circle=ready_clocks::ringSteps;
    if (end-start>=circle) { start=0; end=circle; }
    start=((start%circle)+circle)%circle;
    end=start+std::max(0,end-start);
    using namespace ready_panel_delta;
    if (compare && shadow && arc.on && !stallRim) {
        const auto& table = rimTable();
        for (int row = 0; row < width; ++row) {
            const auto span = rimSpans()[std::min(row,width-1-row)];
            if (span.end <= span.first) continue;
            for (int pass = 0; pass < 2; ++pass) {
                const int a = table.rowFirstStep[row][pass], b = table.rowLastStep[row][pass];
                const int low = std::min(a,b), high = std::max(a,b);
                const bool hit = (high >= start && low < end) || (high+circle >= start && low+circle < end);
                if (!hit) continue;
                const int first = pass ? width-span.end : span.first;
                const int last = pass ? width-span.first : span.end;
                arcRow(transferPixels,first,last,row);
                writeStripe(display,first,row,last-first,1,transferPixels);
            }
        }
        return;
    }
    constexpr int slice=circle/72;
    while (start<end) {
        const int next=std::min(end,(start/slice+1)*slice);
        const auto p=clockRay(start), q=clockRay(next);
        const int x0=180+p.x*164/1024, x1=180+q.x*164/1024;
        const int y0=180+p.y*164/1024, y1=180+q.y*164/1024;
        const int left=std::max(0,std::min(x0,x1)-6), top=std::max(0,std::min(y0,y1)-6);
        const int right=std::min(width,std::max(x0,x1)+7), bottom=std::min(width,std::max(y0,y1)+7);
        paint(display,left,top,right-left,bottom-top,layers,count,true);
        start=next;
    }
}

inline void paintClockControls(Arduino_GFX& lcd, bool timer, const ready_clocks::View& before,
                               const ready_clocks::View& after, const Layer* layers, int count) {
    using S=ready_clocks::State;
    const bool pausedBefore=before.state==S::Paused, paused=after.state==S::Paused;
    const auto highlighted=[](const ready_clocks::View& v) {
        return v.state==S::Ready || v.state==S::Finished ? v.selectedPreset : -1;
    };
    if (timer && before.showPresets!=after.showPresets) {
        paint(lcd,56,201,248,59,layers,count,true);
    } else if (timer && after.showPresets) {
        for (int i=0;i<3;++i) {
            if ((highlighted(before)==i)!=(highlighted(after)==i) || (before.justSaved==i)!=(after.justSaved==i) ||
                 before.presets[i]!=after.presets[i])
                paint(lcd,83+70*i,204,54,54,layers,count,false);
        }
    } else if (!timer && (before.topLap!=after.topLap || before.lapRowsMs!=after.lapRowsMs)) {
        // The centered pause label and each lap row share this region.
        paint(lcd,80,201,208,59,layers,count,false);
    } else if (paused!=pausedBefore && !after.topLap) {
        paint(lcd,125,208,110,30,layers,count,false);
    }
    const bool pairBefore=pausedBefore || before.state==S::Running;
    const bool pair=paused || after.state==S::Running;
    if (pairBefore!=pair) {
        paint(lcd,59,272,242,38,layers,count,true);
    } else if (!pair && before.state!=after.state) {
        paint(lcd,126,279,108,26,layers,count,false);
    } else if (pair) {
        if (pausedBefore!=paused) paint(lcd,60,279,110,26,layers,count,true);
        if (!timer && (pausedBefore!=paused || before.lapFull!=after.lapFull))
            paint(lcd,190,279,110,26,layers,count,true);
    }
}

inline int settingsRows(Layer* layers, const Extras& ui) {
    static const Palette ink(white), secondary(muted), selected(0x98cdbb);
    int n=0;
    for (int i=0;i<3;++i) {
        const bool focus = i==1;
        const int y = 141+44*i;
        if (focus) {
            layers[n++]=place(ready_page_art::focus,ready_page_art::pixels,180,y-24,selected);
            layers[n++]=place(ready_settings_art::next,ready_settings_art::pixels,290,y-7,ink);
        }
        const char* v = ui.values[i] ? ui.values[i] : "";
        const char* l = ui.labels[i] ? ui.labels[i] : "";
        const int right=focus ? 273 : 281;
        const int left=focus ? 61 : 71;
        // V1.1: a long value may use what a short label leaves free.
        const auto value=fitLine(v,false,std::max(86,right-left-8-fitLine(l,focus,999).width));
        const int available = right-left-value.width-8;
        bool bold = focus;
        auto title=fitLine(l,bold,available);
        if (bold && *title.end) {
            bold = false;
            title = fitLine(l,false,available);
        }
        n+=putRun(layers+n,l,title,left,y,bold,focus ? ink : secondary);
        n+=putRun(layers+n,v,value,right-value.width,y,false,focus ? selected : secondary);
    }
    return n;
}

// RC37: the Balor head emblem, tinted like the clock accent: the first lit LED
// channel of the selected scheme, or white when the LED colour is None/unset.
// The scheme colours are stored at LED brightness (about 40%), which is too dark
// for a small emblem, so the hue is kept and brought up to full screen brightness.
static constexpr ready_art::Mask balorHead{0, balor_art::headWidth, balor_art::headHeight};
constexpr int balorGap = 6;
inline uint32_t balorTint(uint32_t c) {
    const uint32_t r = (c >> 16) & 255, g = (c >> 8) & 255, b = c & 255;
    const uint32_t peak = std::max({r, g, b});
    if (!peak) return white;
    auto lift = [peak](uint32_t v) { return std::min<uint32_t>(255, (v * 0xf0 + peak / 2) / peak); };
    return (lift(r) << 16) | (lift(g) << 8) | lift(b);
}
inline const Palette& balorInk() {
    static const Palette none(white);
    static Palette tinted(white);
    static uint32_t tintedFrom = 0xffffffffu;
    for (int i=0;rim==Rim::Scheme && i<3;++i) if (rgb[i]) {
        if (rgb[i] != tintedFrom) { tinted = Palette(balorTint(rgb[i])); tintedFrom = rgb[i]; }
        return tinted;
    }
    return none;
}
inline Layer balorEmblem(int left, int centerY) {
    return {&balorHead, balor_art::headAlpha, left, centerY - balor_art::headHeight/2, &balorInk()};
}

constexpr int modeNameWidth = 97;  // Widest bold name that clears the mode cell's chevron.
constexpr int modeOptionWidth = 66;  // "Eccentric", the widest label beside the mode name.

inline int modeRow(Layer* layers, const ready_modes::View& modes, bool interactive, bool metric = false,
                   bool art = false) {
    static const Palette ink(white), secondary(muted), surface(0x647669);
    const int center=98;
    int n=0;
    const bool inset = weightGaugeTicks >= 0;
    const Layer row = place(ready_page_art::row,ready_page_art::pixels,180,center-21,surface);
    if (inset) {
        // Bring the existing rounded ends inwards without moving the divider.
        constexpr int cap = 21, shift = 18;
        auto left = row, middle = row, right = row;
        left.x += shift; left.cropRight = row.mask->width-cap;
        middle.cropLeft = middle.cropRight = cap+shift;
        right.x -= shift; right.cropLeft = row.mask->width-cap;
        layers[n++] = left; layers[n++] = middle; layers[n++] = right;
    } else layers[n++] = row;
    const int modeCenter = inset ? 119 : (interactive ? 110 : 117);
    if (balorShown(modes, art)) {
        // Head + name share the mode cell's 106 px budget, centred as one group.
        // "Balor Mode" and "TUT Beast" are too wide for one line beside the head,
        // so they stack as two lines.
        const char* name = modes.selectedName();
        constexpr int textBudget = 106-balor_art::headWidth-balorGap;
        const auto whole = fitLine(name,true,999);
        const char* space = std::strchr(name,' ');
        if (whole.width <= textBudget || !space) {
            const auto run = fitLine(name,true,textBudget);
            const int left = modeCenter-(balor_art::headWidth+balorGap+run.width)/2;
            layers[n++] = balorEmblem(left,center);
            n+=putRun(layers+n,name,run,left+balor_art::headWidth+balorGap,center,true,ink);
        } else {
            const TextRun first{space, fitLine(name,true,999).width - fitLine(space,true,999).width};
            const char* second = space+1;
            const auto rest = fitLine(second,true,textBudget);
            const int textWidth = std::max(first.width,rest.width);
            const int left = modeCenter-(balor_art::headWidth+balorGap+textWidth)/2;
            const int textLeft = left+balor_art::headWidth+balorGap;
            layers[n++] = balorEmblem(left,center);
            n+=putRun(layers+n,name,first,textLeft+(textWidth-first.width)/2,center-9,true,ink);
            n+=putRun(layers+n,second,rest,textLeft+(textWidth-rest.width)/2,center+9,true,ink);
        }
    } else {
        // Names wider than Ironforged (97 px) run into the chevron on one line. Two-word
        // names stack, broken at the last space so "TUT Beast Mode" reads TUT Beast over
        // Mode. V1.1: single words (Chainbound, Retribution) use the regular weight, which
        // is narrower, so they are never cut off.
        const char* name = modes.selectedName();
        const char* space = std::strrchr(name,' ');
        const int width = fitLine(name,true,999).width;
        if (width > modeNameWidth && space) {
            const TextRun first{space, width - fitLine(space,true,999).width};
            const auto rest = fitLine(space+1,true,106);
            n+=putRun(layers+n,name,first,modeCenter-first.width/2,center-9,true,ink);
            n+=putRun(layers+n,space+1,rest,modeCenter-rest.width/2,center+9,true,ink);
        } else
            n+=centeredText(layers+n,name,modeCenter,center,106,width <= modeNameWidth,ink);
    }
    if (interactive) layers[n++]=place(ready_settings_art::next,ready_settings_art::pixels,173,center-7,secondary);
    const bool echo = modes.selected==ready_modes::kEcho;
    const char* label=echo ? "Eccentric" : "Per rep";
    char value[24]="Off";
    if (echo) std::snprintf(value,sizeof(value),"%d%%",modes.eccentricPercent);
    else ready_weight::formatProgression(value, sizeof(value), modes.perRepKg(), metric);
    if (inset && modes.perRepKg() != 0) {
        char perRep[32];
        std::snprintf(perRep,sizeof(perRep),"%s/rep",value);
        return n+centeredText(layers+n,perRep,240,center,104,true,ink);
    }
    // V1.1: beside the full "Eccentric" label a bold percentage touches the pill's edge,
    // so Echo's value uses the regular weight.
    const auto l=fitLine(label,false,modeOptionWidth), v=fitLine(value,!echo,81);
    const int left=(inset ? 240 : 249)-(l.width+6+v.width)/2;
    n+=putRun(layers+n,label,l,left,center,false,secondary);
    n+=putRun(layers+n,value,v,left+l.width+6,center,!echo,ink);
    return n;
}

// The caller may build its labels into temporary buffers. Compare their values
// and own the cache between draws, including when the same buffer is reused.
struct ExtraCache {
    std::string texts[7];
    bool inspected=false;
    bool toggle=false, on=false, two=false, rep=false, target=false;
    int seconds=-1, dialValue=-1, clockMask=-1, clockCursor=-1;
    bool favorites=true;
    uint32_t working=0;
    ready_fault::Record previousFault;
    ready_fault::Temperatures temps;
    int volume=-1;
    bool update(Page page, const Extras& ui) {
        bool dirty=false;
        auto updateText=[&](int slot,const char* s) {
            s=s ? s : "";
            if (texts[slot]!=s) {texts[slot]=s;dirty=true;}
        };
        if (page==Page::Speaker) {
            updateText(0,ui.speakerStatus);
            if (volume!=ui.speakerVolume) {volume=ui.speakerVolume;dirty=true;}
        } else if (page==Page::MachineDiagnostics) {
            dirty = !ui.fault.matches(previousFault) || std::memcmp(&temps,&ui.temps,sizeof(temps)) != 0;
            previousFault = ui.fault;
            temps = ui.temps;
        } else if (page==Page::Bluetooth) {
            updateText(0,ui.bluetoothTitle);updateText(1,ui.bluetoothTrainer);updateText(2,ui.bluetoothDetail);
            for (int i=0;i<3;++i) updateText(3+i,ui.labels[i]);
        } else if (isMenuPage(page)) {
            for (int i=0;i<3;++i) {updateText(i,ui.labels[i]);updateText(i+3,ui.values[i]);}
            updateText(6,ui.menuHint);
        } else if (page==Page::SettingEditor) {
            updateText(0,ui.editorTitle);updateText(1,ui.editorValue);updateText(2,ui.editorHint);
            dirty=dirty || toggle!=ui.editorToggle || on!=ui.editorOn || dialValue!=ui.dialValue;
        } else if (page==Page::Summary) {
            updateText(0,ui.summaryTitle);updateText(1,ui.summaryDetail);
            updateText(2,ui.summaryReps);updateText(3,ui.summaryStats);updateText(4,ui.summarySpeed);
            updateText(5,ui.summaryWeight);
            dirty=dirty || working!=ui.workingReps || two!=ui.twoOverlays;
        } else if (page==Page::Ready) {
            dirty=rep!=ui.repCue || inspected!=ui.inspectConnection;
            if (ui.inspectConnection) {updateText(0,ui.bluetoothTitle);updateText(1,ui.bluetoothTrainer);}
        }
        if (page == Page::Ready || clockPage(page) || page == Page::ClockVisibility)
            dirty = dirty || clockMask != ui.clockMask;
        if (page == Page::ClockVisibility) dirty = dirty || clockCursor != ui.clockCursor || favorites != ui.timerFavorites;
        clockMask = ui.clockMask;
        clockCursor = ui.clockCursor;
        favorites = ui.timerFavorites;
        inspected=ui.inspectConnection;
        toggle=ui.editorToggle;on=ui.editorOn;two=ui.twoOverlays;
        rep=ui.repCue;target=ui.targetCue;
        working=ui.workingReps;seconds=ui.remainingSeconds;dialValue=ui.dialValue;
        return dirty;
    }
};

inline bool dialNumber(const char* str) {
    return str && *str && std::strspn(str,"0123456789:")==std::strlen(str);
}

inline void begin(Arduino_GFX&) {
    ready_panel_delta::valid = false;
    tiltedArcShown = false;
    lastPage = lastTarget = lastStatus = -1;
    lastName.clear();
    lastFeedback = nullptr;
}

// V1.1: the text and heads of one custom color screen, over custom_face's shapes.
inline int customLayers(Layer* layers, const custom_color::Editor& e, bool heads, bool showEnds) {
    using custom_color::Step;
    static const Palette ink(white), secondary(muted), onPill(background, custom_face::pillFill);
    static const Palette onFocus(white, custom_face::focusFill);
    static Palette headInk[4];
    static const char* const colorTitles[] = {"Color 1 of 3", "Color 2 of 3", "Color 3 of 3"};
    static const char* const shadeTitles[] = {"Shade 1 of 3", "Shade 2 of 3", "Shade 3 of 3"};
    int n = 0;
    const auto head = [&](int slot, const ready_art::Mask& mask, int x, int y, uint32_t color, uint32_t under) {
        headInk[slot] = Palette(color, under);
        layers[n++] = place(mask, custom_heads::pixels, x, y - mask.height/2, headInk[slot]);
    };
    const char* title = "Your colors";
    if (e.step == Step::Kind) title = "Steady or rotating?";
    else if (e.step == Step::Color) title = e.draft.rotating ? colorTitles[e.slot] : "Pick a color";
    else if (e.step == Step::Shade) title = e.draft.rotating ? shadeTitles[e.slot] : "Pick a shade";
    n += centeredText(layers+n, title, 180, 99, 230, true, ink);
    if (e.step == Step::Kind) {
        const bool rotating = e.draft.rotating;
        if (heads) {
            head(0, custom_heads::medium, 116, 152, custom_color::color(e.draft.picks[0]), rotating ? background : custom_face::focusFill);
            for (int i = 0; i < custom_color::slots; ++i)
                head(1+i, custom_heads::small, 212+32*i, 152, custom_color::color(e.draft.picks[i]), rotating ? custom_face::focusFill : background);
        }
        n += centeredText(layers+n, "Steady", 116, 191, 100, false, rotating ? secondary : onFocus);
        n += centeredText(layers+n, "Rotating", 244, 191, 100, false, rotating ? onFocus : secondary);
        n += centeredText(layers+n, "Turn dial to choose", 180, 226, 240, false, secondary);
    } else if (e.step == Step::Preview) {
        for (int i = 0; heads && i < custom_color::slots; ++i) {
            const uint32_t c = custom_color::color(e.draft.picks[i]);
            const bool lit = i == e.playing;
            head(i, lit ? custom_heads::playing : custom_heads::medium, 100+80*i, 160, lit ? c : custom_color::mix(background,c,450), background);
        }
        n += centeredText(layers+n, heads ? "Tap a head to change it" : "Tap a color to change it", 180, 216, 260, false, secondary);
    } else {
        if (heads) head(0, custom_heads::large, 180, e.draft.rotating ? 153 : 164, custom_color::color(e.pick()), background);
        if (e.step == Step::Shade && showEnds) {
            n += centeredText(layers+n, "Dark", 140, 311, 60, false, secondary);
            n += centeredText(layers+n, "Pale", 220, 311, 60, false, secondary);
        }
    }
    layers[n++] = place(ready_led_art::back, ready_led_art::pixels, 118, 248, ink);
    n += centeredText(layers+n, e.saves() ? "Save" : "Next", 242, 268, 80, false, onPill);
    return n;
}

inline void draw(Arduino_GFX& display, double targetLb, ReadyLinkStatus status,
                 Page page, const char* schemeName, const uint32_t* colors,
                 bool quickSteps, const ready_modes::View& modes,
                 const char* feedbackText = nullptr, const ready_reps::View& trainerReps = {}, int batteryLevel = -1, const Extras& ui = {}) {
    static const Palette ink(white), secondary(muted), offline(0xe9c985);
    // RC31: a pending rep (top of the movement, not yet confirmed by the
    // trainer) is shown as the next working number in grey, as in Phoenix.
    ready_reps::View reps = trainerReps;
    if (reps.pendingRep && reps.phase == ready_reps::Phase::Active) ++reps.working;
    else reps.pendingRep = false;
    const char* name = schemeName ? schemeName : "";
    const Rim nextRim = colors ? Rim::Scheme : (*name ? Rim::Off : Rim::Unset);
    const bool clock=clockPage(page);
    static ready_clocks::View previousClock;
    const bool clockControls=clock && previousClock.controlsDiffer(ui.clock);
    const bool clockFeedback=clock && previousClock.voiceFeedback!=ui.clock.voiceFeedback;
    const bool pressChanged=clock && (previousClock.pressX!=ui.clock.pressX || previousClock.pressY!=ui.clock.pressY);
    const bool clockTicks=clock && (pressChanged || clockFeedback || clockControls ||
                                    previousClock.seconds!=ui.clock.seconds);
    bool changed = nextRim != rim || lastPage != static_cast<int>(page) || lastName != name;
    // RC33: the arc rim for this frame.
    static ArcRim previousArc;
    ArcRim nextArc;
    constexpr int fullRing = ready_clocks::ringSteps;
    if (page == Page::Timer || page == Page::Stopwatch) {
        nextArc.on = true;
        nextArc.lit = ui.clock.progress;
    } else if (page == Page::Ready && reps.phase == ready_reps::Phase::Active &&
               reps.source == ready_reps::Source::Trainer && !ui.inspectConnection) {
        // Range of motion: the learned rep range fills 300 degrees of the ring.
        const auto& iv = reps.insight;
        nextArc.on = true;
        nextArc.lit = iv.romPermille > 0 ? std::min(fullRing, iv.romPermille * 600 / 1000) : 0;
        nextArc.tick = iv.tickPermille >= 0 ? std::min(fullRing - 1, iv.tickPermille * 600 / 1000) : -1;
        nextArc.litRgb = iv.slowing ? 0xff514du : iv.shortRep ? 0xf4a640u : 0u;  // RC34: failure red wins.
        nextArc.flash = ui.repCue;  // Once a set. The TUT target cue can come on every rep.
    } else if (page == Page::Summary && ui.restTotalMs) {
        nextArc.on = true;
        nextArc.lit = int(uint64_t(ui.restRemainingMs) * fullRing / ui.restTotalMs);
        nextArc.flash = ui.restPulse;
    }
    if (nextArc.on != previousArc.on) changed = true;
    // RC33: balance bars only while both cables work during a set.
    const bool barsShown = nextArc.on && page == Page::Ready;
    const int nextBarLeft = barsShown && reps.insight.leftBar >= 0 && reps.insight.rightBar >= 0 ? reps.insight.leftBar : -1;
    const int nextBarRight = nextBarLeft >= 0 ? reps.insight.rightBar : -1;
    const bool barsChanged = nextBarLeft != barLeft || nextBarRight != barRight;
    const int previousBarLeft = barLeft, previousBarRight = barRight;
    barLeft = nextBarLeft;
    barRight = nextBarRight;
    const bool arcChanged = nextArc != previousArc;
    arc = nextArc;
    paintingClock = clock;
    if (ui.metric != lastMetric) changed = true;
    if (reps.bootStopPending != lastReps.bootStopPending ||
        (page == Page::Ready && (reps.needsDock != lastReps.needsDock ||
         (reps.returningToDeck() && reps.deckStatus != lastReps.deckStatus)))) changed = true;
    const bool echo = modes.selected == ready_modes::kEcho;
    const bool returning = reps.returningToDeck();
    const bool counting = reps.source != ready_reps::Source::Idle && !returning;
    const Readout center = readout(reps);
    const bool loadVisible = page == Page::Ready && showsLoad(reps);
    const bool showWeightGauge = ui.weightGauge && page == Page::Ready && !echo && !counting &&
        (reps.phase == ready_reps::Phase::Idle || returning) && !reps.bootStopPending && !ui.inspectConnection;
    const int previousTicks = weightGaugeTicks;
    if (showWeightGauge != (previousTicks >= 0)) changed = true;
    const double boundedLb = std::max(0.0, std::min(double(ready_weight::maxLb),targetLb));
    weightGaugeTicks = showWeightGauge ? int(std::ceil(boundedLb * gaugeTickCount / ready_weight::maxLb)) : -1;
    const bool sameActiveSet = page == Page::Ready && reps.phase == ready_reps::Phase::Active &&
                               lastReps.phase == reps.phase && lastReps.source == reps.source;
    const bool repLayout = sameActiveSet && loadVisible != showsLoad(lastReps);
    const int live = reps.load.currentTenths(ui.metric), previousLive = lastReps.load.currentTenths(ui.metric);
    const bool liveChanged = loadVisible && live != previousLive;
    const bool tut = modes.selected == ready_modes::kTut || modes.selected == ready_modes::kTutBeast;
    const bool detailChanged = loadVisible && (echo ?
        (ui.metric ? reps.load.peakTenthsKg != lastReps.load.peakTenthsKg : reps.load.peakTenthsLb != lastReps.load.peakTenthsLb) :
        tut && (reps.load.targetReached != lastReps.load.targetReached || reps.load.lastRep != lastReps.load.lastRep ||
                (live < 0) != (previousLive < 0)));
    // RC33: the caption and the loading colour also redraw the load lines.
    const bool captionChanged = loadVisible && (insightCaption(reps.insight) != insightCaption(lastReps.insight) ||
        reps.insight.shortRep != lastReps.insight.shortRep || reps.insight.slowing != lastReps.insight.slowing);
    const bool rampChanged = loadVisible && reps.insight.ramping != lastReps.insight.ramping;
    const bool loadChanged = liveChanged || detailChanged || captionChanged || rampChanged;
    const bool firstWorkingCredit = loadVisible && !lastReps.working && reps.working;
    const bool batteryChanged = batteryLevel != lastBatteryLevel;
    const bool modeWithOption = modes.showComplications && modeOption(modes) != Action::None &&
                                (!counting || reps.phase == ready_reps::Phase::Active);
    const bool compactOption = page == Page::Ready && !counting && !returning && !reps.bootStopPending &&
                               !modes.showComplications && modeOption(modes) != Action::None;
    static ExtraCache cache;
    const bool timerChanged = page == Page::Summary && ui.remainingSeconds != cache.seconds;
    // V1.1: the TUT target cue changes only its line, so a rep number never waits for a full redraw.
    const bool targetCueChanged = sameActiveSet && ui.targetCue != cache.target;
    if (targetCueChanged && !loadVisible) changed = true;
    if (cache.update(page, ui)) changed = true;
    if ((page == Page::Training || page == Page::Ready) && modes.showComplications != lastModes.showComplications) changed = true;
    if (page == Page::Settings && quickSteps != lastQuickSteps) changed = true;
    if (page == Page::Training && (modes.countdownSeconds != lastModes.countdownSeconds ||
                                   modes.countdownEnabled != lastModes.countdownEnabled)) changed = true;
    if (page == Page::Ready && modes.selected != lastModes.selected) changed = true;
    if ((page == Page::ModePicker || page == Page::ModeVisibility) && modes.cursor != lastModes.cursor)
        changed = true;
    if (page == Page::ModeVisibility && modes.mask != lastModes.mask) changed = true;
    const bool draftChanged = isValueEditor(page) && modes.draft != lastModes.draft;
    // RC37: Balor images on/off redraws the faces that use them.
    static bool lastBalorArt = true;
    if (ui.balorArt != lastBalorArt && (page == Page::Ready || page == Page::ModePicker)) changed = true;
    lastBalorArt = ui.balorArt;
    static bool lastFiendish = false;  // RC37: Fiendish Theme renames modes on every face.
    if (ready_modes::fiendishTheme() != lastFiendish) changed = true;
    lastFiendish = ready_modes::fiendishTheme();
    const bool balorFace = balorPicker(page, modes, ui.balorArt);
    balorPosterOn = balorFace;
    const bool showStall = page == Page::Ready && reps.stallStopped &&
        (reps.phase == ready_reps::Phase::Stopping || reps.phase == ready_reps::Phase::StopUnknown ||
         (returning && ui.stallFlash));
    const bool flash = ui.stallFlash && (page == Page::Ready || page == Page::Summary);
    if (reps.stallStopped != lastReps.stallStopped || stallRim != flash) changed = true;
    const bool weakChanged = page == Page::Ready && reps.weakSignal != lastReps.weakSignal;
    stallRim = flash;
    cueRim = page==Page::Ready && reps.phase==ready_reps::Phase::Active && ui.repCue;
    rim = nextRim;
    if (colors) {
        for (int i = 0; i < 3; ++i) {
            if (colors[i] != rgb[i] || lastPage < 0) {
                rgb[i] = colors[i];
                rimInk[i] = Palette(rgb[i] ? rgb[i] : background);
                uint32_t bright=0;
                for (int shift=0;shift<=16;shift+=8) {
                    const uint32_t channel=(rgb[i]>>shift)&255;
                    bright |= ((255+2*channel)/3) << shift;
                }
                litRimInk[i]=Palette(bright);
                changed = true;
            }
        }
    }
    prepareArcInk();
    const double weight = targetLb;
    const bool statusChanged = static_cast<int>(status) != lastStatus;
    if (isMenuPage(page) && statusChanged) changed = true;
    if (page == Page::Ready && !counting &&
        (modes.loadSetup(weight) != lastModes.loadSetup(lastTarget) ||
         reps.armed != lastReps.armed || reps.voicePrompt != lastReps.voicePrompt ||
         reps.pickupPrompt != lastReps.pickupPrompt || reps.pickupBlocker != lastReps.pickupBlocker || statusChanged)) changed = true;
    if (page == Page::Ready && (reps.source != lastReps.source || reps.phase != lastReps.phase ||
        (!sameActiveSet && (center != readout(lastReps) || (counting && reps.status != lastReps.status))))) changed = true;
    const bool repsChanged = page == Page::Ready && center != Readout::Target &&
        (reps.working != lastReps.working || reps.warmup != lastReps.warmup || reps.pendingRep != lastReps.pendingRep ||
         reps.warmupTarget != lastReps.warmupTarget || reps.setupSeconds != lastReps.setupSeconds);
    const bool targetChanged = page == Page::Ready && center == Readout::Target &&
        (echo ? modes.echoLevel != lastModes.echoLevel : weight != lastTarget);
    const bool optionChanged = page == Page::Ready && modeWithOption &&
        (echo ? modes.eccentricPercent != lastModes.eccentricPercent : modes.perRepKg() != lastModes.perRepKg());
    if (optionChanged) changed = true;
    const ready_art::Mask* feedback = nullptr;
    if (feedbackText) {
        if (std::strcmp(feedbackText, "Not saved") == 0) feedback = &ready_led_art::notSaved;
        else if (page == Page::Settings) {
            if (std::strcmp(feedbackText, "Waiting for trainer") == 0) feedback = &ready_led_art::waiting;
            else if (std::strcmp(feedbackText, "LED send failed") == 0) feedback = &ready_led_art::sendFailed;
        }
    }
    const bool feedbackChanged = lastFeedback != feedback;
    // V1.1: the custom color screens. A turn moves the marker and recolors the
    // middle; every other step is a new picture.
    static custom_color::Editor previousEditor;
    const auto* editor = page == Page::CustomColor ? ui.customEditor : nullptr;
    const bool heads = ready_modes::fiendishTheme();
    bool customTurned = false;
    if (editor) {
        custom_face::rgb565 = rgb565;
        if (lastPage == int(page) && !(*editor == previousEditor)) {
            const bool ringStep = editor->step == custom_color::Step::Color || editor->step == custom_color::Step::Shade;
            customTurned = ringStep && editor->step == previousEditor.step && editor->slot == previousEditor.slot;
            if (!customTurned) changed = true;
        }
        if (feedbackChanged) changed = true;
        if (changed || customTurned) custom_face::build(*editor,heads);
    } else if (page == Page::LedPicker && ui.customEntry) {
        custom_face::rgb565 = rgb565;
        custom_face::buildListEntry(*ui.customEntry);
    } else custom_face::clear();
    if (balorFace && (statusChanged || batteryChanged || feedbackChanged)) changed = true;  // RC37 footer
    const bool weightOnly = previousTicks != weightGaugeTicks && !changed && !statusChanged &&
                            !feedbackChanged && !batteryChanged;
    if (previousTicks != weightGaugeTicks) changed = true;
    // Moving from calibration to the load readout changes only the center of Home.
    const bool repLayoutOnly = repLayout && !changed && !statusChanged && !feedbackChanged && !batteryChanged;
    if (repLayout) changed = true;
    if (!targetCueChanged && !customTurned && !arcChanged && !barsChanged && !clockTicks && !changed && !statusChanged && !targetChanged && !feedbackChanged && !draftChanged && !timerChanged &&
        !repsChanged && !batteryChanged && !loadChanged && !weakChanged) return;

    const bool fromClock = lastPage == int(Page::Timer) || lastPage == int(Page::Stopwatch);
    const bool clockNavigation = (clock && lastPage == int(Page::Ready)) || (fromClock && page == Page::Ready);
    // RC31: Home keeps its pixel shadow during sets too, and every Home update
    // is diffed against it. Only changed pixels go to the panel, in one burst
    // after the frame is composed, so a new rep appears at once instead of
    // being wiped down the screen six rows at a time.
    prepareTiltedArc();
    ready_panel_delta::prepare(clock || editor || (page == Page::Ready && !reps.bootStopPending),
                               clock || clockNavigation || page == Page::Ready || (editor && lastPage == int(page)));
    // Compose all visible text into the same frame as the ring when a scheme
    // changes. This keeps the status and scheme name visible through each turn.
    // Kept out of the loop-task stack. The menu has three rows of at most 264 px each.
    static Layer layers[256];
    int count = 0;
    static int clockDecorationCount=0, clockDigitCount=0;
    if (clock) {
        // All these layers refer to immutable glyph masks and persistent palettes.
        // An ordinary second or ring tick reuses the existing presets, lap rows,
        // buttons and navigation dots already in the layer array.
        if (changed || clockControls || clockFeedback) {
            clockDecorationCount=clockDecorations(layers,page,ui.clock);
            clockDecorationCount+=clockPageDots(layers+clockDecorationCount,page,ui.clockMask);
        }
        if (changed || clockControls || clockFeedback || previousClock.seconds!=ui.clock.seconds)
            clockDigitCount=clockDigits(layers+clockDecorationCount,ui.clock.seconds,page==Page::Timer);
        count=clockDecorationCount+clockDigitCount;
        if (ui.clock.pressX>=0) {
            static constexpr ready_art::Mask pressMark{0,12,3};
            static constexpr uint8_t pixels[18]{0x7f,0xff,0xff,0xff,0xff,0xf7,0xff,0xff,0xff,
                                                0xff,0xff,0xff,0x7f,0xff,0xff,0xff,0xff,0xf7};
            layers[count++]=place(pressMark,pixels,ui.clock.pressX,ui.clock.pressY,ink);
        }
    } else if (editor && (changed || customTurned)) {
        count += customLayers(layers,*editor,heads,!feedback);
    } else if (changed && (page == Page::LedPicker || page == Page::ModePicker || page == Page::ModeVisibility || page == Page::ClockVisibility)) {
        using namespace ready_settings_art;
        if (page == Page::LedPicker) {
            layers[count++] = place(ready_led_art::title, ready_led_art::pixels,180,101,secondary);
            if (ui.customEntry)
                count += centeredText(layers+count,ui.customEntry->set ? "Tap name to change it" : "Make your own color",180,217,260,false,secondary);
            else layers[count++] = place(ready_led_art::hint, ready_led_art::pixels,180,211,secondary);
            count += nameLayers(*name ? name : "Select a color", layers+count, 80-count);
        } else if (page == Page::ClockVisibility) {
            count += centeredText(layers+count,"Clock pages",180,105,240,true,secondary);
            count += nameLayers(ui.clockCursor == 0 ? "Timer" : ui.clockCursor == 1 ? "Stopwatch" : "Timer favorites",layers+count,24,153);
            layers[count++] = place(turnBrowse, pixels,180,187,secondary);
        } else if (balorFace) {
            // RC37: the poster carries the title and labels; only the footer is live.
        // RC37: one live footer: save feedback first, else connection and battery.
        static const Palette warn(0xe9c985);
        if (feedback) {
            const char* text = feedback == &ready_led_art::notSaved ? "Not saved" :
                               feedback == &ready_led_art::waiting ? "Waiting for trainer" : "LED send failed";
            count+=centeredText(layers+count,text,180,balorFooterY,200,false,feedback == &ready_led_art::waiting ? secondary : warn);
        } else {
            const char* link = status == ReadyLinkStatus::Connected ? "Connected" :
                               status == ReadyLinkStatus::Connecting ? "Connecting" :
                               status == ReadyLinkStatus::Unavailable ? "Unavailable" : "Searching";
            const auto& icon = ready_battery_art::small;  // V1.1
            const auto a = fitLine(link,false,140);
            const int left = 180-(a.width+6+icon.outline.width)/2;
            count+=putRun(layers+count,link,a,left,balorFooterY,false,status == ReadyLinkStatus::Unavailable ? warn : secondary);
            count+=batteryLayers(batteryLevel,layers+count,left+a.width+6+icon.outline.width/2,balorFooterY-icon.outline.height/2,icon);
        }
        } else {
            const bool editing = page == Page::ModeVisibility;
            layers[count++] = place(editing ? visibilityTitle : modeTitle, pixels,180,96,secondary);
            layers[count++] = place(turnBrowse, pixels,180,editing ? 187 : 205,secondary);
            count += nameLayers(ready_modes::name(modes.cursor), layers+count, 80-count, editing ? 153 : 162);
        }
        const int buttonTop = 248;
        if (!balorFace) layers[count++] = place(ready_led_art::back, ready_led_art::pixels,118,buttonTop,ink);
        if (page == Page::ModeVisibility || page == Page::ClockVisibility) {
            const bool clockEditor = page == Page::ClockVisibility;
            const int bit = 1 << (clockEditor ? ui.clockCursor : modes.cursor);
            const bool visible = clockEditor && ui.clockCursor == 2 ? ui.timerFavorites :
                                 bool((clockEditor ? ui.clockMask : modes.mask) & bit);
            const bool finalMode = !clockEditor && modes.mask == bit;
            if (clockEditor && ui.clockCursor == 2)  // RC35: Timer favorites row.
                count += centeredText(layers+count, visible ? "Shown on Timer" : "Hidden", 180, 221, 240, false, secondary);
            else
                layers[count++] = place(finalMode ? keepOne : (visible ? shown : hidden), pixels,180,211,secondary);
            layers[count++] = place(visible ? hide : show, pixels,242,248,finalMode ? secondary : ink);
        } else if (page == Page::LedPicker && ui.customEntry && !ui.customEntry->set) {
            static const Palette onPill(background, custom_face::pillFill);
            count += centeredText(layers+count,"Choose",242,268,84,false,onPill);
        } else if (!balorFace) {
            layers[count++] = place(ready_led_art::apply, ready_led_art::pixels,242,buttonTop,ink);
        }
    } else if (changed && isValueEditor(page)) {
        using namespace ready_editor_art;
        const auto& title = page == Page::PerRepEditor ? repTitle : eccTitle;
        layers[count++] = place(title,pixels,180,96,secondary);
        layers[count++] = place(turnHint,pixels,180,222,secondary);
        layers[count++] = place(ready_led_art::back, ready_led_art::pixels,118,248,ink);
        layers[count++] = place(ready_led_art::apply, ready_led_art::pixels,242,248,ink);
    } else if (changed && page == Page::MachineDiagnostics) {
        // RC35: Phoenix's fault labels, then the raw words and live temperatures.
        static char lines[4][48];
        static char raw[32], temps[48];
        count+=centeredText(layers+count,"Last trainer fault",180,92,260,true,ink);
        int y=150;
        if (ui.fault.present()) {
            count+=centeredText(layers+count,ui.fault.trainer,180,120,282,false,secondary);
            int shown=0;
            for (int w=0; w<4 && shown<3; ++w) {
                if (!ui.fault.words[w]) continue;
                char what[40];
                ready_fault::label(w,ui.fault.words[w],what,sizeof(what));
                std::snprintf(lines[shown],sizeof(lines[shown]),"%s: %s",ready_fault::category(w),what);
                count+=centeredText(layers+count,lines[shown],180,y,290,false,ink);
                y+=24; ++shown;
            }
            std::snprintf(raw,sizeof(raw),"%04X %04X %04X %04X",unsigned(ui.fault.words[0]),unsigned(ui.fault.words[1]),
                          unsigned(ui.fault.words[2]),unsigned(ui.fault.words[3]));
            count+=centeredText(layers+count,raw,180,y,260,false,secondary);
        } else {
            count+=centeredText(layers+count,"No trainer fault recorded",180,y,282,false,secondary);
        }
        if (ui.temps.count) {
            size_t used=std::snprintf(temps,sizeof(temps),"Temps");
            for (int i=0;i<ui.temps.count && used<sizeof(temps);++i)
                used+=std::snprintf(temps+used,sizeof(temps)-used," %u",unsigned(ui.temps.value[i]));
        } else std::snprintf(temps,sizeof(temps),"Temps: connect the trainer");
        count+=centeredText(layers+count,temps,180,252,290,false,secondary);
        count+=centeredText(layers+count,"Back",180,283,190,true,ink);
    } else if (changed && page == Page::FirmwareVersion) {
        count+=centeredText(layers+count,ready_menu::label(ready_menu::Item::FirmwareVersion),180,104,250,true,ink);
        count+=centeredText(layers+count,ready_bluetooth_ui::firmware,180,176,240,true,ink);
        count+=centeredText(layers+count,"Back",180,283,190,true,ink);
    } else if (changed && page == Page::Speaker) {
        // RC36: speaker status, volume on the dial, Pair and Disconnect.
        static const Palette highlight(0x98cdbb);
        static char volumeText[20];
        std::snprintf(volumeText,sizeof(volumeText),"Volume %d%%",ui.speakerVolume);
        count+=centeredText(layers+count,ready_menu::label(ready_menu::Item::Speaker),180,92,250,true,ink);
        count+=centeredText(layers+count,ui.speakerStatus ? ui.speakerStatus : "",180,124,290,false,secondary);
        count+=centeredText(layers+count,volumeText,180,166,240,true,ink);
        count+=centeredText(layers+count,"Turn to change",180,192,240,false,secondary);
        count+=centeredText(layers+count,"Pair",114,234,110,true,highlight);
        count+=centeredText(layers+count,"Disconnect",246,234,124,true,secondary);
        count+=centeredText(layers+count,"Back",180,283,190,true,ink);
    } else if (changed && page == Page::Bluetooth) {
        count+=centeredText(layers+count,ui.bluetoothTitle,180,89,240,true,ink);
        count+=centeredText(layers+count,ui.bluetoothTrainer,180,110,272,false,secondary);
        static const Palette btFocus(0x98cdbb);
        for (int i=0;i<3;++i) {
            const int y=141+i*44;
            if (i==1) layers[count++]=place(ready_page_art::focus,ready_page_art::pixels,180,y-24,btFocus);
            count+=centeredText(layers+count,ui.labels[i],180,y,248,i==1,i==1 ? ink : secondary);
        }
        count+=detailText(layers+count,ui.bluetoothDetail,264,secondary);
        count+=centeredText(layers+count,"Back",180,304,125,true,ink);
    } else if (changed && isMenuPage(page)) {
        const bool training = page == Page::Training;
        count+=nameLayers(page == Page::VoiceOptions ? "Voice control" : training ? "Training" : "Settings",layers+count,16,96);
        count+=settingsRows(layers+count,ui);
        if (reps.bootStopPending)
            count+=centeredText(layers+count,"Previous stop pending",180,264,250,true,offline);
        else count+=centeredText(layers+count,ui.menuHint,180,264,260,false,secondary);
        if (page == Page::VoiceOptions)
            count+=centeredText(layers+count,"Back",180,290,122,true,ink);
        else
            count+=pageDots(layers+count,training ? 0 : 2,3);
    } else if (changed && page == Page::SettingEditor) {
        count+=centeredText(layers+count,ui.editorTitle,180,98,252,true,ink);
        const char* value=ui.editorValue ? ui.editorValue : "";
        const int valueY = ui.countdownEditor ? 148 : 160;
        if (dialNumber(value)) count+=numberLayers(value,layers+count,ui.countdownEditor,valueY,ink);
        else if (strcmp(value,"On")==0 || strcmp(value,"Off")==0) {
            const auto& word=strcmp(value,"On")==0 ? ready_page_art::on : ready_page_art::off;
            layers[count++]=place(word,ready_page_art::pixels,180,160-word.height/2,ink);
        } else count+=nameLayers(value,layers+count,48,161);
        if (ui.dialValue>=0) {
            char number[12];
            if (ui.dialValue>ui.dialMin) {
                std::snprintf(number,sizeof(number),"%d",ui.dialValue-1);
                const char* previous = ui.dialValue == 1 ? (ui.stallEditor ? "Default" : "Off") : number;
                count+=centeredText(layers+count,previous,76,valueY+1,62,true,secondary);
            }
            if (ui.dialValue<ui.dialMax) {
                std::snprintf(number,sizeof(number),"%d",ui.dialValue+1);
                count+=centeredText(layers+count,number,284,valueY+1,48,true,secondary);
            }
        }
        if (ui.hapticEditor) {
            static const Palette highlight(0x98cdbb);
            count+=centeredText(layers+count,ui.editorHint,180,189,260,false,secondary);
            layers[count++]=place(ready_page_art::pill,ready_page_art::pixels,180,198,highlight);
            count+=centeredText(layers+count,"Test",180,217,100,true,ink);
        } else if (ui.editorToggle) {
            static const Palette highlight(0x98cdbb);
            if (ui.countdownEditor)
                count+=centeredText(layers+count,ui.editorHint,180,186,258,false,secondary);
            layers[count++]=place(ready_page_art::pill,ready_page_art::pixels,180,198,highlight);
            count+=centeredText(layers+count,ui.editorOn ? "On" : "Off",180,217,100,true,ink);
        } else count+=centeredText(layers+count,ui.editorHint,180,219,260,false,secondary);
        layers[count++]=place(ready_led_art::back,ready_led_art::pixels,118,248,ink);
        layers[count++]=place(ready_led_art::apply,ready_led_art::pixels,242,248,ink);
    } else if (changed && page == Page::Summary) {
        // RC33: Set Summary and Rest on one page. The rest counts down on the rim.
        static const Palette warn(0xf4a640);
        count+=centeredText(layers+count,ui.summaryTitle,180,80,250,true,ink);
        char number[16];
        std::snprintf(number,sizeof(number),"%lu",static_cast<unsigned long>(ui.workingReps));
        count+=numberLayers(number,layers+count,false,157,ink);
        count+=centeredText(layers+count,ui.summaryReps ? ui.summaryReps : "working reps",180,210,270,false,secondary);
        // One row: range and balance in grey, speed drop coloured only if large.
        const char* stats = ui.summaryStats;
        const char* speed = ui.summarySpeed;
        if (stats || speed) {
            char joined[96];
            std::snprintf(joined,sizeof(joined),"%s%s",stats ? stats : "",stats && speed ? " · " : "");
            const auto left = fitLine(joined,false,280);
            const auto right = speed ? fitLine(speed,false,280-left.width) : TextRun{speed,0};
            const int x = 180-(left.width+right.width)/2;
            count+=putRun(layers+count,joined,left,x,230,false,secondary);
            if (speed) count+=putRun(layers+count,speed,right,x+left.width,230,false,ui.summarySpeedWarn ? warn : secondary);
        }
        int line = (stats || speed) ? 249 : 230;
        if (ui.summaryWeight) { count+=centeredText(layers+count,ui.summaryWeight,180,line,270,false,secondary); line += 19; }
        if (ui.summaryDetail && *ui.summaryDetail) {
            count+=centeredText(layers+count,ui.summaryDetail,180,line,250,false,ink);
            line += 19;
        }
        layers[count++]=place(ready_page_art::dismiss,ready_page_art::pixels,180,std::max(262,line+4),ink);
    } else if (changed && page == Page::Ready) {
        using namespace ready_rep_art;
        if (showStall && !ui.inspectConnection) {
            static const Palette warning(0xff8b80);
            char reason[48];
            std::snprintf(reason,sizeof(reason),"%s · %d s stall",ready_modes::name(reps.review.mode),ui.stallSeconds);
            count+=centeredText(layers+count,reason,180,103,268,true,warning);
        } else if (ui.inspectConnection) {
            count+=centeredText(layers+count,ui.bluetoothTitle,180,90,240,true,ink);
            count+=centeredText(layers+count,ui.bluetoothTrainer,180,111,260,false,secondary);
        } else if (modeWithOption) count+=modeRow(layers+count,modes,!counting,ui.metric,ui.balorArt);
        else if (balorShown(modes,ui.balorArt)) {
            // RC37: Training Variations off: head + name centred as one group.
            const int first = count;
            count+=nameLayers(modes.selectedName(),layers+count,72,103,!counting);
            const int shift = (balor_art::headWidth+balorGap)/2;
            for (int i=first;i<count;++i) layers[i].x += shift;
            if (count > first) layers[count++] = balorEmblem(layers[first].x-balorGap-balor_art::headWidth,103);
        }
        else count+=nameLayers(modes.selectedName(),layers+count,72,103,!counting);
        using ready_reps::Phase;
        const bool cableTest = reps.source == ready_reps::Source::Motion;
        // Buttons and hints follow the command state, including ambiguous stops.
        const ready_art::Mask* hint = nullptr;
        const ready_art::Mask* control = nullptr;
        const char* message = nullptr;
        switch (reps.phase) {
            case Phase::Countdown:
                if (reps.setupSeconds) {
                    if (reps.spokenStart)
                        layers[count++] = place(ready_workout_art::countdownHint,ready_workout_art::pixels,180,222,secondary);
                    else
                        count += centeredText(layers+count,ready_reps::pickupHint(ready_reps::PickupPrompt::Settle),
                                              180,228,280,false,secondary);
                } else {
                    message = "Hold steady";
                    if (!reps.spokenStart)
                        count += centeredText(layers+count,"Movement detected",180,137,260,false,secondary);
                }
                count += centeredText(layers+count,reps.spokenStart ? "Move to cancel" : "Return to rest to cancel",
                                      180,reps.setupSeconds ? 248 : 222,248,false,secondary);
                control = &ready_workout_art::cancel;
                break;
            case Phase::Starting:
                message = "Starting workout";
                control = &ready_workout_art::endSet;
                break;
            case Phase::Active:
                if (!reps.warmup && !reps.working) hint = &ready_workout_art::waitingTrainer;
                control = &ready_workout_art::endSet;
                break;
            case Phase::Stopping:
                message = "Sending stop";
                break;
            case Phase::StopUnknown:
                message = "Stop unconfirmed";
                hint = &ready_workout_art::stopUnknown;
                control = &ready_workout_art::retryStop;
                break;
            case Phase::StartFailed:
                message = "Start failed";
                hint = &ready_workout_art::rack;
                layers[count++] = place(done,pixels,180,271,ink);
                break;
            case Phase::StopSent:
            case Phase::Idle:
                if (cableTest) {
                    layers[count++] = place(reps.working ? testReps : testWarmup,pixels,180,224,secondary);
                    if (reps.status != ready_reps::Status::Receiving)
                        layers[count++] = place(reps.status == ready_reps::Status::Unavailable ? unavailable : waitingMotion,
                                                pixels,180,249,secondary);
                    layers[count++] = place(done,pixels,180,271,ink);
                } else {
                    if (echo)
                        layers[count++] = place(ready_workout_art::adaptive,ready_workout_art::pixels,180,229,secondary);
                    else if (ui.metric)
                        count+=centeredText(layers+count,"kg per cable",180,239,220,false,secondary);
                    else
                        layers[count++] = place(ready_art::units,ready_art::pixels,180,229,secondary);
                    if (returning) {
                        count+=centeredText(layers+count,ready_reps::deckHint(reps.deckStatus),180,251,268,false,secondary);
                        if (showRetryAtHome(reps.deckStatus))
                            layers[count++]=place(ready_workout_art::retryStop,ready_workout_art::pixels,180,271,ink);
                    } else if (reps.bootStopPending) {
                        count+=centeredText(layers+count,"Previous stop pending",180,256,244,true,offline);
                        count+=centeredText(layers+count,"Connect trainer to clear",180,276,252,false,offline);
                    } else if (status == ReadyLinkStatus::Connected && reps.needsDock) {
                        count+=centeredText(layers+count,ready_reps::deckHint(ready_reps::DeckStatus::ReturnHandles),180,261,268,false,secondary);
                    } else {
                        const auto setup = modes.loadSetup(weight);
                        if (setup == ready_modes::LoadSetup::FirstOldSchool) {
                            if (showWeightGauge) {
                                const char* range = ui.metric ? "First check: 1 to 4.5 kg" : "First check: 2.2 to 10 lb";
                                count+=centeredText(layers+count,range,180,253,224,false,secondary);
                                count+=centeredText(layers+count,"Per rep Off",180,271,188,false,secondary);
                            } else count+=centeredText(layers+count,ready_modes::firstOldSchoolHint(ui.metric),180,261,278,false,secondary);
                        }
                        else if (setup == ready_modes::LoadSetup::BelowMinimum)
                            count+=centeredText(layers+count,ready_modes::minimumWeightHint(ui.metric),180,261,278,false,secondary);
                        else if (ui.metric && (setup == ready_modes::LoadSetup::TestWeight || setup == ready_modes::LoadSetup::TestWeightPerRep))
                            count+=centeredText(layers+count,"First check: 4.5 kg · Per rep Off",180,261,275,false,secondary);
                        else if (setup == ready_modes::LoadSetup::InvalidProgression)
                            count+=centeredText(layers+count,"Per rep: -3 to +3 kg",180,261,260,false,secondary);
                        else if (setup == ready_modes::LoadSetup::InvalidEchoOptions)
                            count+=centeredText(layers+count,"Check Echo level and eccentric",180,261,260,false,secondary);
                        else if (setup == ready_modes::LoadSetup::Ready && status == ReadyLinkStatus::Connected) {
                            using ready_reps::VoicePrompt;
                            if (reps.voicePrompt == VoicePrompt::Speak)
                                count+=centeredText(layers+count,ready_reps::voiceStartHint,180,261,280,false,secondary);
                            else if (reps.voicePrompt == VoicePrompt::Unavailable)
                                count+=centeredText(layers+count,"Voice unavailable · check Training",180,261,280,false,secondary);
                            else if (reps.pickupBlocker)
                                count+=detailText(layers+count,reps.pickupBlocker,261,secondary);
                            else
                                count+=centeredText(layers+count,ready_reps::pickupHint(reps.pickupPrompt),180,261,280,false,secondary);
                        }
                        else hint = readyHint(modes,weight);
                    }
                    if (compactOption) {
                        const char* label = echo ? "Eccentric" : "Per rep";
                        const auto option = fitLine(label,true,130);
                        const int left = (width-option.width-15)/2;
                        count+=putRun(layers+count,label,option,left,289,true,secondary);
                        layers[count++]=place(ready_settings_art::next,ready_settings_art::pixels,left+option.width+11,282,secondary);
                    }
                    count+=pageDots(layers+count,1,3);
                    count+=clockPageDots(layers+count,Page::Ready,ui.clockMask);
                }
                break;
        }
        if (message) count += nameLayers(message,layers+count,80-count,170);
        if (hint) {
            const int hintY = message ? 222 : (counting ? 248 : 253);
            layers[count++] = place(*hint,ready_workout_art::pixels,180,hintY,
                                    reps.phase == Phase::StopUnknown ? offline : secondary);
        }
        if (control) layers[count++] = place(*control,ready_workout_art::pixels,180,271,ink);
    }
    if (isValueEditor(page) && (changed || draftChanged)) {
        const int first = count;
        using namespace ready_editor_art;
        if (page == Page::PerRepEditor) {
            char value[24];
            ready_weight::formatProgression(value, sizeof(value), modes.draft, ui.metric);
            count+=nameLayers(value,layers+count,24,161);
            const char* meaning = modes.draft < 0 ? "Regression per cable" :
                                  modes.draft > 0 ? "Progression per cable" : "No per-rep change";
            count+=centeredText(layers+count,meaning,180,202,240,false,secondary);
        } else {
            const auto& value = eccValues[(modes.draft-100)/10];
            layers[count++] = place(value,pixels,180,161-value.height/2,ink);
            layers[count++] = place(eccHint,pixels,180,196,secondary);
        }
        if (!changed) paint(display,45,127,270,88,layers+first,count-first,true);
    }
    if (page==Page::Summary && ui.restTotalMs && (changed || timerChanged)) {
        // RC33: the rest time sits above the title; the rim shows how much is left.
        const int seconds=std::max(0,ui.remainingSeconds);
        char time[24];
        if (seconds) std::snprintf(time,sizeof(time),"Rest %d:%02d",seconds/60,seconds%60);
        else std::snprintf(time,sizeof(time),"Rest complete");
        const int first=count;
        count+=centeredText(layers+count,time,180,102,200,true,seconds ? secondary : ink);
        if (!changed) paint(display,80,92,200,20,layers+first,count-first,false);
    }
    if ((changed || firstWorkingCredit || targetCueChanged) && page==Page::Ready && reps.phase==ready_reps::Phase::Active &&
        !ui.repCue && !ui.targetCue) {
        const int first = count;
        if (loadVisible && !reps.working)
            count+=centeredText(layers+count,"Awaiting first working rep",180,213,250,false,secondary);
        else if (reps.working && ui.stopAtRep > 0) {
            // RC35: Stop at top is on; say where the set will end.
            char label[32];
            std::snprintf(label,sizeof(label),"Reps \xC2\xB7 ends at rep %d",ui.stopAtRep);
            count+=centeredText(layers+count,label,180,loadVisible ? 213 : 234,250,false,secondary);
        } else
            layers[count++]=place(reps.working ? ready_rep_art::repsLabel : ready_rep_art::warmupLabel,
                                  ready_rep_art::pixels,180,loadVisible ? 203 : 224,secondary);
        if (!changed) paint(display,55,203,250,20,layers+first,count-first,true);
    }
    if ((changed || targetCueChanged) && page==Page::Ready && reps.phase==ready_reps::Phase::Active && (ui.repCue || ui.targetCue)) {
        const int first = count;
        static const Palette accent(0x98e4cf);
        const bool startReference = modes.perRepKg() != 0;
        const char* cue = "Rep reminder";
        if (ui.targetCue)
            cue = ui.repCue ? (startReference ? "Rep reminder · Start hit" : "Rep reminder · At target") :
                              (startReference ? "Starting weight reached" : "Target reached");
        count+=centeredText(layers+count,cue,180,loadVisible ? 213 : 229,250,true,accent);
        if (!changed) paint(display,55,203,250,20,layers+first,count-first,true);
    }
    if (!balorFace && (changed || feedbackChanged)) {
        const int feedbackTop = compactOption ? 325 : (((page == Page::Ready && !counting) || isMenuPage(page)) ? 286 : 308);
        if (feedback) {
            const Palette& color = feedback == &ready_led_art::waiting ? secondary : offline;
            layers[count++] = place(*feedback, ready_led_art::pixels,180,feedbackTop,color);
        }
        if (!changed) paint(display,112,feedbackTop-1,136,18,feedback ? &layers[count-1] : nullptr,
                            feedback ? 1 : 0,true);
    }
    if (page==Page::Ready && (changed || weakChanged) &&
        (reps.phase==ready_reps::Phase::Active || lastReps.weakSignal)) {
        // RC31: the set keeps running through a Bluetooth gap; say so.
        const int first=count;
        if (reps.weakSignal && reps.phase==ready_reps::Phase::Active)
            count+=centeredText(layers+count,"Weak Bluetooth signal",180,308,220,false,offline);
        if (!changed) paint(display,70,296,220,24,layers+first,count-first,true);
    }
    if (!balorFace && (changed || statusChanged || clockTicks || customTurned)) {
        const ready_art::Mask* mask = &ready_art::searching;
        const Palette* color = &secondary;
        switch (status) {
        case ReadyLinkStatus::Searching: break;
        case ReadyLinkStatus::Connecting: mask = &ready_art::connecting; break;
        case ReadyLinkStatus::Connected: mask = &ready_art::connected; color = &ink; break;
        case ReadyLinkStatus::Unavailable: mask = &ready_art::unavailable; color = &offline; break;
        }
        const int statusTop = showWeightGauge || editor ? 60 : 52;
        layers[count++] = place(*mask,ready_art::pixels,180,statusTop,*color);
        if (!changed && statusChanged) paint(display,75,statusTop,210,17,&layers[count-1],1,true);
    }
    if (!balorFace && (changed || batteryChanged || clockTicks || customTurned)) {
        const int first = count;
        const int batteryTop = showWeightGauge || editor ? 39 : 26;
        count += batteryLayers(batteryLevel,layers+count,180,batteryTop,ready_battery_art::large);
        if (!changed && batteryChanged) paint(display,155,batteryTop,50,21,layers+first,count-first,true);
    }
    // The upper line is the live value. The lower line is a TUT result, an
    // Echo peak, or a fixed caption; most samples change only the upper line.
    const int loadTop = (liveChanged || rampChanged) ? 223 : 247;
    const int loadHeight = ((detailChanged || captionChanged) ? 269 : 247) - loadTop;
    if (loadVisible && (changed || loadChanged)) {
        const int first = count;
        count += loadLayers(reps.load,modes,weight,layers+count,ui.metric,reps.insight);
        if (!changed) paint(display,37,loadTop,286,loadHeight,layers+first,count-first,true);
    }
    if (page == Page::Ready && center == Readout::Target && echo && (changed || targetChanged)) {
        static_assert(sizeof(ready_settings_art::levels) / sizeof(ready_art::Mask) == ready_modes::kLevelCount,
                      "Echo level artwork must match the model");
        const auto& level = ready_settings_art::levels[modes.echoLevel];
        const int centerY = 171;
        layers[count++] = place(level,ready_settings_art::pixels,180,centerY-level.height/2,ink);
        if (!changed) paint(display,52,centerY-28,256,59,&layers[count-1],1,false);
    } else if (page == Page::Ready && center != Readout::Message && (changed || targetChanged || repsChanged)) {
        char text[24];
        if (center == Readout::Countdown)
            std::snprintf(text,sizeof(text),"%lu",static_cast<unsigned long>(reps.setupSeconds));
        else if (center == Readout::Warmup || (center == Readout::Reps && !reps.working))
            std::snprintf(text,sizeof(text),"%lu/%lu",static_cast<unsigned long>(reps.warmup),static_cast<unsigned long>(reps.warmupTarget));
        else if (center == Readout::Reps)
            std::snprintf(text,sizeof(text),"%lu",static_cast<unsigned long>(reps.working));
        else
            ready_weight::formatTarget(text,sizeof(text),weight,ui.metric);
        const int firstDigit = count;
        count += numberLayers(text,layers+count,false,loadVisible ? 161 : 172,
                              center == Readout::Reps && reps.pendingRep ? secondary : ink);
        if (!changed) paint(display,35,loadVisible ? 119 : 130,290,
                            84,layers+firstDigit,count-firstDigit,showWeightGauge);
        if (!changed && ready_tilt::tilt) {
            // Show a new number before composing anything else.
            ready_panel_delta::flush(display,transferPixels,transferCapacity,132);
            ready_tilt::send(display,transferPixels,transferCapacity,ready_tilt::numberTop,ready_tilt::numberBottom);
        }
    }
    if (!changed && sameActiveSet && !lastReps.warmup && !lastReps.working && (reps.warmup || reps.working)) {
        const auto& hint = ready_workout_art::waitingTrainer;
        paint(display,180-hint.width/2,248,hint.width,hint.height,nullptr,0,false);
    }
    if (clockTicks && !changed) {
        if (pressChanged) {
            if (previousClock.pressX>=0)
                paint(display,previousClock.pressX-6,previousClock.pressY,12,3,layers,count,true);
            if (ui.clock.pressX>=0)
                paint(display,ui.clock.pressX-6,ui.clock.pressY,12,3,layers,count,true);
        }
        const bool changedState=previousClock.state!=ui.clock.state;
        if (changedState) {
            paintClockControls(display,page==Page::Timer,previousClock,ui.clock,layers,count);
            ready_panel_delta::flush(display,transferPixels,transferCapacity,290);
        }
        if (previousClock.seconds!=ui.clock.seconds) {
            paintClockDigits(display,previousClock.seconds,page==Page::Timer,layers+clockDecorationCount,clockDigitCount);
            if (clockControls && !changedState)
                ready_panel_delta::flush(display,transferPixels,transferCapacity,158);
        }
        if (clockFeedback) paint(display,58,83,244,26,layers,count,false);
        if (clockControls && !changedState) paintClockControls(display,page==Page::Timer,previousClock,ui.clock,layers,count);
    }
    if (changed) {
        if (weightOnly) {
            const auto* ticks = gaugeTicks();
            for (int i = std::min(previousTicks,weightGaugeTicks); i < std::max(previousTicks,weightGaugeTicks); ++i)
                paint(display,ticks[i].x-tickBoxRadius,ticks[i].y-tickBoxRadius,
                      2*tickBoxRadius+1,2*tickBoxRadius+1,layers,count,true);
            paint(display,35,130,290,84,layers,count,true);
        } else if (repLayoutOnly) {
            paint(display,35,118,290,152,layers,count,true);
        } else {
            if (clockNavigation && !counting && !reps.bootStopPending) {
                // Deliver the new page title before composing its digits, controls
                // and rim. The same paint order works without the PSRAM shadow.
                paint(display,60,80,240,32,layers,count,true);
                ready_panel_delta::flush(display,transferPixels,transferCapacity,90);
                paint(display,0,80,60,32,layers,count,true);
                paint(display,300,80,60,32,layers,count,true);
                paint(display,0,0,width,80,layers,count,true);
                paint(display,0,112,width,width-112,layers,count,true);
            } else paint(display,0,0,width,width,layers,count,true);
            ready_panel_delta::valid = ready_panel_delta::capture;
        }
        lastName = name;
        lastPage = static_cast<int>(page);
    }
    if (customTurned && !changed) {
        for (const custom_color::Editor* e : {static_cast<const custom_color::Editor*>(&previousEditor), editor}) {
            const auto p = custom_face::at(custom_face::markerDegrees(*e),custom_face::ringMiddle);
            const int left = std::max(0,int(p.x)-19), top = std::max(0,int(p.y)-19);
            paint(display,left,top,std::min(width,int(p.x)+21)-left,std::min(width,int(p.y)+21)-top,layers,count,true);
        }
        paint(display,120,114,120,108,layers,count,true);
    }
    if (editor) previousEditor = *editor;
    // RC33: repaint the bars whose height changed.
    if (barsChanged && !changed) {
        if (nextBarLeft != previousBarLeft) paint(display,barLeftX,barTop,barWidth,barHeight,layers,count,false);
        if (nextBarRight != previousBarRight) paint(display,barRightX,barTop,barWidth,barHeight,layers,count,false);
    }
    // RC33: repaint only the part of the arc rim that changed.
    // RC34: a moved tick repaints only around its old and new places.
    if (arcChanged && !changed && arc.on) {
        const auto& before = previousArc;
        if (before.flash != arc.flash || before.litRgb != arc.litRgb) {
            paintClockArc(display,0,fullRing,layers,count);
        } else {
            if (before.lit != arc.lit) {
                const int low=std::min(before.lit,arc.lit), high=std::max(before.lit,arc.lit);
                paintClockArc(display,low,high,layers,count);
            }
            if (before.tick != arc.tick) {
                if (before.tick >= 0) paintClockArc(display,before.tick-2,before.tick+3,layers,count);
                if (arc.tick >= 0) paintClockArc(display,arc.tick-2,arc.tick+3,layers,count);
            }
        }
    }
    previousArc = arc;
    const int priorityY = clockNavigation ? 90 : (clock && previousClock.state != ui.clock.state ? 274 : 132);
    ready_panel_delta::flush(display,transferPixels,transferCapacity,priorityY);
    ready_panel_delta::capture = ready_panel_delta::compare = false;
    ready_tilt::flush(display,transferPixels,transferCapacity);
    updateTiltedArc(display);
    if (clock) previousClock=ui.clock;
    lastFeedback = feedback;
    lastBatteryLevel = batteryLevel;
    lastStatus = static_cast<int>(status);
    lastTarget = weight;
    lastMetric = ui.metric;
    lastQuickSteps = quickSteps;
    lastModes = modes;
    lastReps = reps;
}
}  // namespace ready_face
