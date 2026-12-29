#include <Arduino.h>
#include <Preferences.h>
#include "panel.hpp"
#include "ready_link.hpp"
#include "ready_modes.hpp"
#include "ready_face.hpp"
#include "ready_battery.hpp"
#include "ready_menu.hpp"
#include "ready_haptic.hpp"
#include "ready_voice.hpp"
#include "ready_sleep.hpp"
#include "ready_bluetooth_ui.hpp"
#include "ready_audio.hpp"
#include "ready_dial_input.hpp"
#include "rotary.hpp"
#include "touch_retry.hpp"
#include "ready_led_colors.hpp"
#include "ready_custom_color.hpp"
#include "landing.hpp"

constexpr uint32_t kSaveDelayMs = 1200;

Preferences settings;
ready_battery::Reader battery;
int batteryLevel = -1;
bool storageReady = false;
bool panelReady = false;
bool encoderReady = false;
bool touchBusReady = false;
double targetLb = ready_weight::minLb;
int savedTargetCode = 0;
ready_dial_input::Response dialResponse;
ready_sleep::IdleTimer screenIdle;
uint32_t lastInputMs = 0;
constexpr int kSchemeCount = custom_color::choices;  // The fixed colors, then Custom.
custom_color::Choice customColor;
custom_color::Editor customEditor;
uint32_t customPlayAt = 0;
int selectedScheme = -1;
int previewScheme = 0;
ready_face::Page page = ready_face::Page::Ready;
ready_face::Page editorOrigin = ready_face::Page::Ready;
bool quickSteps = false;
bool saveFailed = false;
ready_modes::View modeView;
int savedModes = modeView.packed();
int savedOptions = modeView.optionsPacked();
bool savedComplications = false;
bool modeSaveFailed = false;
uint32_t modeChangedAt = 0;
ready_menu::Prefs reviewPrefs;
ready_menu::Menu menu;
ready_bluetooth_ui::Panel bluetoothPanel;
ready_face::Page bluetoothOrigin = ready_face::Page::Ready;
bool inspectConnection = false;
const char* bluetoothNotice = nullptr;
const char* lastBluetoothMessage = nullptr;
uint32_t displayedFaultRevision = 0;
uint32_t bluetoothNoticeAt = 0;
const char* hapticTestStatus = nullptr;
bool microphoneReady = false;
const char* voiceTestResult = nullptr;
uint32_t voiceTestGeneration = 0;
ready_review::Cues setCues;
ready_review::Stats completedSet;
ready_insight::Summary completedInsight;  // RC33
const char* completedInterruption = nullptr;
ready_review::Overlay postSet;
bool pendingFirstLoadCheck = false;
bool repCueVisible = false;
bool repFlashVisible = false;   // RC33: rim pulse on a confirmed working rep.
uint32_t repFlashAt = 0;
bool repFlashPending = false;
bool speedBuzzed = false;  // RC34: one velocity-loss buzz per set.    // RC34: the flash starts one pass after the new rep number is drawn.
constexpr uint32_t kRepFlashMs = 500;
bool targetCueVisible = false;
bool stallFlashVisible = false;
bool clockReturnHeld = false;
uint32_t stallFlashAt = 0;
uint32_t repCueAt = 0, targetCueAt = 0;
constexpr uint32_t kCueDurationMs = 1250;

#include "ready_clock_controls.hpp"

bool isClockPage();
ready_voice::Intent clockAllowedVoice();
bool dispatchClockVoice(ready_voice::Intent heard, uint32_t capturedAt);
extern uint32_t clockVoiceGeneration;

ready_voice::Intent previewVoiceWords() {
    using ready_menu::Item;
    using ready_voice::Intent;
    if (page != ready_face::Page::SettingEditor || !menu.draftOn) return Intent::None;
    if (menu.focus == Item::VoiceStart && reviewPrefs.voiceStart) return Intent::Start;
    if (menu.focus == Item::VoiceStop && reviewPrefs.voiceStop) return Intent::Stop;
    if (menu.focus == Item::ClockVoice && reviewPrefs.clockVoice && reviewPrefs.clockMask) {
        auto words = Intent::Start | Intent::Stop | Intent::Pause | Intent::Reset | Intent::Resume;
        if (reviewPrefs.clockMask & ready_menu::timerBit) words = words | Intent::Repeat;
        if (reviewPrefs.clockMask & ready_menu::stopwatchBit) words = words | Intent::Lap;
        return words;
    }
    return Intent::None;
}

void applyVoiceSetting(bool restoreAtBoot) {
    ready_voice::setContext(ready_voice::Intent::None, 0);
    const bool enabled = reviewPrefs.anyVoice();
    const bool initialized = ready_voice::setEnabled(enabled, restoreAtBoot);
    microphoneReady = enabled && initialized;
    readyLinkSetVoice(reviewPrefs.voiceStart, reviewPrefs.voiceStop, microphoneReady);
    voiceTestResult = nullptr;
}

void serviceVoiceCommands() {
    using ready_voice::Destination;
    using ready_voice::Intent;
    if (!microphoneReady) return;
    if (!ready_voice::available()) {
        microphoneReady = false;
        voiceTestResult = nullptr;
        readyLinkSetVoice(reviewPrefs.voiceStart, reviewPrefs.voiceStop, false);
        return;
    }
    ready_voice::Context context;
    const auto preview = previewVoiceWords();
    if (preview != Intent::None) {
        context = {preview, voiceTestGeneration, Destination::Preview};
    } else if (page == ready_face::Page::Ready) {
        context = readyLinkVoiceContext();
    } else if ((reviewPrefs.clockMask & ready_face::clockBit(page)) && reviewPrefs.clockVoice) {
        const auto destination = page == ready_face::Page::Timer ? Destination::Timer : Destination::Stopwatch;
        context = {clockAllowedVoice(), clockVoiceGeneration, destination};
    }
    ready_voice::setContext(context.allowed, context.generation, context.destination);
    ready_voice::Recognition recognition;
    const Intent heard = ready_voice::poll(millis(), &recognition);
    if (ready_voice::isClock(context.destination) && recognition.label) {
        clockVoiceLabel = recognition.label;
        voiceLabelPage = page;
        clockVoiceAt = millis();
        clockDirty = true;
    }
    if (heard == Intent::None) return;
    if (context.destination == Destination::Preview) voiceTestResult = recognition.label;
    else if (context.destination == Destination::Trainer) readyLinkVoiceCommand(heard, context.generation);
    else if (dispatchClockVoice(heard, recognition.capturedAt)) {
        // A spoken Start can immediately be followed by Pause or Lap, even
        // while painting the controls for the new state.
        ready_voice::setContext(clockAllowedVoice(), clockVoiceGeneration, context.destination, true);
    }
}

bool onPostSetPage() {
    return page == ready_face::Page::Summary;
}

ready_face::Page menuPage() {
    if (menu.isVoiceSwitch()) return ready_face::Page::VoiceOptions;
    return menu.group == ready_menu::Group::Training ? ready_face::Page::Training : ready_face::Page::Settings;
}

void openMenuFromHome(ready_menu::Group group) {
    if (page != ready_face::Page::Ready || !readyLinkTryBrowse()) return;
    if (menu.isVoiceSwitch()) menu.focus = ready_menu::Item::VoiceControl;
    menu.selectGroup(group);
    page = menuPage();
}

bool isMenuDetail(ready_face::Page current) {
    using ready_face::Page;
    return current == Page::SettingEditor || current == Page::LedPicker ||
           current == Page::ModeVisibility || current == Page::ClockVisibility || current == Page::FirmwareVersion || current == Page::MachineDiagnostics ||
           current == Page::Speaker;
}

void showPostSetPage() {
    page = ready_face::Page::Summary;  // RC33: Summary and Rest are one page.
}

bool collectFinishedSet() {
    ready_reps::View finished;
    const bool enabled = reviewPrefs.summaryOn;
    if (!readyLinkTakeFinishedSet(finished, enabled)) return false;
    completedSet = finished.review;
    completedInsight = finished.insightSummary;
    completedInterruption = finished.interruptedReason;
    pendingFirstLoadCheck = modeView.firstLoadCheck && completedSet.working > 0 &&
                            completedSet.mode == ready_modes::kOldSchool;
    // RC34: one setting. The summary page shows for its duration and counts it
    // down on the rim as the rest; turning the dial there still adjusts it.
    const int summarySeconds = reviewPrefs.summaryOn ? reviewPrefs.summarySeconds : 0;
    postSet.begin(finished.endedMs, summarySeconds, summarySeconds);
    if (postSet.visible(ready_link::nowMs())) {
        showPostSetPage();
    } else {
        page = ready_face::Page::Ready;
        readyLinkEnablePickup(true);
    }
    return true;
}

void closePostSet() {
    postSet.dismiss();
    page = ready_face::Page::Ready;
    readyLinkEnablePickup(true);
    dialResponse = {};
}

bool overlayBehindBluetooth() {
    return page == ready_face::Page::Bluetooth &&
           bluetoothOrigin == ready_face::Page::Summary;
}

void closeBluetooth(bool connected) {
    const bool fromOverlay = overlayBehindBluetooth();
    page = connected ? ready_face::Page::Ready : bluetoothOrigin;
    bluetoothPanel.clearWatch();
    if (fromOverlay && (connected || !postSet.visible(ready_link::nowMs()))) closePostSet();
    else if (page == ready_face::Page::Ready) readyLinkEnablePickup(true);
    dialResponse = {};
}

void bluetoothBack() {
    if (bluetoothPanel.screen == ready_bluetooth_ui::Screen::Controls) closeBluetooth(false);
    else bluetoothPanel.open(ready_bluetooth_ui::Screen::Controls);
}

void moveBluetooth(int direction) {
    const auto state=readyLinkPairing();
    bluetoothPanel.move(direction,ready_bluetooth_ui::options(bluetoothPanel.screen,state).count);
}

void chooseBluetooth() {
    using namespace ready_bluetooth_ui;
    const auto state=readyLinkPairing();
    const Options choices=options(bluetoothPanel.screen,state);
    // Bind every touch to the row that was visible, even if the worker has
    // completed a scan or changed connection state since the last frame.
    const Command command=bluetoothPanel.shown;
    const char* identity=bluetoothPanel.shownIdentity;
    if (command==Command::None || bluetoothPanel.focus>=choices.count) return;
    const auto& row=choices.rows[bluetoothPanel.focus];
    if (row.command!=command || std::strcmp(row.identity,identity)!=0) return;
    bool accepted=true;
    switch (command) {
    case Command::Search:
        accepted=readyLinkSearch();
        if (accepted) {
            bluetoothPanel.clearWatch();
            bluetoothPanel.open(Screen::Nearby);
        }
        break;
    case Command::Connect:
    case Command::Select:
        accepted=command==Command::Connect ? readyLinkConnect() : readyLinkSelect(identity);
        if (accepted) {
            bluetoothPanel.watch(identity);
            bluetoothPanel.open(Screen::Controls);
        }
        break;
    case Command::Disconnect:
        accepted=readyLinkDisconnect();
        if (accepted) bluetoothPanel.clearWatch();
        break;
    case Command::AutoConnect: accepted=readyLinkSetAutoConnect(!state.autoConnect); break;
    case Command::AskForget: bluetoothPanel.open(Screen::Forget); break;
    case Command::Cancel: bluetoothPanel.open(Screen::Controls); break;
    case Command::Forget:
        accepted=readyLinkForget();
        if (accepted) {
            bluetoothPanel.clearWatch();
            bluetoothPanel.open(Screen::Controls);
        }
        break;
    case Command::None: break;
    }
    if (!accepted) {
        bluetoothNotice="Action unavailable. Check trainer status.";
        bluetoothNoticeAt=millis();
    }
    bluetoothPanel.dirty=true;
}

void saveModes() {
    const int value = modeView.packed();
    const int options = modeView.optionsPacked();
    if (storageReady && value != savedModes && settings.putInt("mode-state", value) == sizeof(int32_t))
        savedModes = value;
    if (storageReady && options != savedOptions && settings.putInt("set-options", options) == sizeof(int32_t))
        savedOptions = options;
    if (storageReady && modeView.showComplications != savedComplications &&
        settings.putBool("show-comp", modeView.showComplications))
        savedComplications = modeView.showComplications;
    modeSaveFailed = value != savedModes || options != savedOptions || modeView.showComplications != savedComplications;
    modeChangedAt = millis();
}

void publishWorkoutSelection() {
    const int perRepKg = modeView.perRepKg();
    const bool eligible = panelReady && touchBusReady && encoderReady && storageReady &&
                          modeView.loadSetup(targetLb) == ready_modes::LoadSetup::Ready;
    readyLinkSetWorkout(eligible, targetLb, perRepKg, modeView.countdownSeconds,
                        modeView.selected, modeView.echoLevel, modeView.eccentricPercent,
                        reviewPrefs.stallSeconds, modeView.countdownEnabled);
}

void queueSelectedLed() {
    const auto scheme = custom_color::schemeAt(selectedScheme, customColor);
    readyLinkSetLed(scheme.rgb, scheme.brightness, scheme.cycle);
}

void saveLedChoice(int index) {
    const auto scheme = custom_color::schemeAt(index, customColor);
    saveFailed = !storageReady || settings.putString("led-scheme", scheme.name) == 0;
}

// Saves a finished custom color and selects it. If it cannot be stored, the
// chooser stays open and says so.
void finishCustomColor() {
    auto choice = customEditor.draft;
    choice.set = true;
    saveFailed = !storageReady || settings.putUInt(custom_color::storageKey, choice.packed()) != sizeof(uint32_t);
    if (saveFailed) return;
    customColor = choice;
    selectedScheme = custom_color::listIndex;
    saveLedChoice(selectedScheme);
    queueSelectedLed();
    page = menuPage();
}

void restoreLedChoice() {
    customColor = custom_color::Choice::restore(settings.getUInt(custom_color::storageKey, 0));
    auto name = settings.getString("led-scheme", "");
    // V1.1-colors had two more. Navy is Blue now; American Eagle becomes a
    // rotating Custom color unless one is already saved.
    if (name == "Navy") {
        name = "Blue";
        settings.putString("led-scheme", "Blue");
    } else if (name == "American Eagle") {
        if (!customColor.set) customColor = custom_color::eagle();
        if (settings.putUInt(custom_color::storageKey, customColor.packed()) == sizeof(uint32_t))
            settings.putString("led-scheme", custom_color::name);
        name = custom_color::name;
    }
    for (int i = 0; i < kSchemeCount; ++i) {
        if (i == custom_color::listIndex && !customColor.set) continue;
        if (name == custom_color::schemeAt(i, customColor).name) {
            selectedScheme = i;
            queueSelectedLed();
            break;
        }
    }
}

const char* bluetoothReadiness(const ready_pairing::View& state, ReadyLinkStatus status) {
    if (state.locked || status != ReadyLinkStatus::Connected) return readyLinkReadiness();
    if (!storageReady) return "Settings storage unavailable";
    if (!encoderReady) return "Weight dial unavailable";
    if (!touchBusReady) return "Touch controls unavailable";
    using ready_modes::LoadSetup;
    switch (modeView.loadSetup(targetLb)) {
    case LoadSetup::FirstOldSchool: return ready_modes::firstOldSchoolHint(reviewPrefs.metric);
    case LoadSetup::TestWeight:
    case LoadSetup::TestWeightPerRep: return reviewPrefs.metric ? "First check: 4.5 kg, per rep Off" : "First check: 10 lb, per rep Off";
    case LoadSetup::EchoOptions: return "First check: Hard or Harder, eccentric 100%";
    case LoadSetup::InvalidEchoOptions: return "Check Echo level and eccentric load";
    case LoadSetup::InvalidProgression: return "Select a valid per-rep change";
    case LoadSetup::PerRepOff: return "Set per-rep change to Off";
    case LoadSetup::BelowMinimum: return ready_modes::minimumWeightHint(reviewPrefs.metric);
    case LoadSetup::Unsupported: return "Check the mode and target range";
    case LoadSetup::Ready: return readyLinkReadiness();
    }
    return readyLinkReadiness();
}

// The picture and the touch coordinates always turn together.
void setScreenRotation(int step) {
    if (panelReady) {
        const int before = ready_panel::rotation;
        step = ready_panel::setRotation(step);
        if (step != before) ready_face::begin(ready_panel::display());
    }
    touch_retry::setRotation(step);
}

// What the drawing and the touch areas need to know about the custom color.
void addCustomColor(ready_face::Extras& ui) {
    if (page == ready_face::Page::CustomColor) ui.customEditor = &customEditor;
    if (page == ready_face::Page::LedPicker && previewScheme == custom_color::listIndex) ui.customEntry = &customColor;
}

void drawReady(ReadyLinkStatus status, ReadyLedStatus ledStatus, const ready_reps::View& reps) {
    if (!panelReady) return;
    const int index = page == ready_face::Page::LedPicker ? previewScheme : selectedScheme;
    const char* name = nullptr;
    const uint32_t* colors = nullptr;
    uint32_t visible[3]{};
    if (index >= 0) {
        const auto scheme = custom_color::schemeAt(index, customColor);
        name = led_presets::displayName(scheme, reviewPrefs.fiendish);
        const bool empty = index == custom_color::listIndex && !customColor.set;
        if (!empty && led_presets::screenColors(scheme, visible)) colors = visible;
    }
    const char* feedback = nullptr;
    if (saveFailed || modeSaveFailed) feedback = "Not saved";
    else if (ledStatus == ReadyLedStatus::Failed) feedback = "LED send failed";
    else if (ledStatus == ReadyLedStatus::Pending) feedback = "Waiting for trainer";
    ready_face::Extras ui;
    ui.metric = reviewPrefs.metric;
    addCustomColor(ui);
    if (page == ready_face::Page::MachineDiagnostics)
    {
        ui.fault = readyLinkLastFault(displayedFaultRevision);
        ui.temps = readyLinkTemperatures();
    }
    ui.weightGauge = reviewPrefs.weightGauge;
    ready_modes::setFiendishTheme(reviewPrefs.fiendish);  // RC37: display names only
    ui.clockMask = reviewPrefs.clockMask;
    ui.clockCursor = menu.clockCursor;
    ui.timerFavorites = reviewPrefs.timerPresets;
    static char speakerStatus[64];
    if (page == ready_face::Page::Speaker) {
        ui.speakerStatus = ready_audio::describe(speakerStatus, sizeof(speakerStatus));
        ui.speakerVolume = reviewPrefs.speakerVolume;
    }
    ui.stopAtRep = modeView.selected == ready_modes::kEcho || modeView.selected == ready_modes::kEccentricOnly
                   ? 0 : reviewPrefs.stopAtTop;
    if (isClockPage()) ui.clock=clockView(millis());
    char rowValues[3][24]{}, editorValue[16]{}, title[48]{}, detail[112]{};
    char summaryReps[64]{}, summaryStats[64]{}, summarySpeed[24]{}, summaryWeight[48]{};
    ready_pairing::View bluetooth{};
    ready_bluetooth_ui::Options btRows{};
    if (page == ready_face::Page::Bluetooth || inspectConnection) {
        using namespace ready_bluetooth_ui;
        bluetooth=readyLinkPairing();
        ui.inspectConnection=inspectConnection;
        std::snprintf(title,sizeof(title),"Bluetooth · %s",ready_bluetooth_ui::firmware);
        ui.bluetoothTitle=title;
        ui.bluetoothTrainer=*bluetooth.trainer ? bluetooth.trainer : "No trainer selected";
        if (page == ready_face::Page::Bluetooth) {
            if (bluetoothPanel.screen==Screen::Nearby) {
                ui.bluetoothTitle="Nearby trainers";
                ui.bluetoothTrainer="Select the ID on your trainer";
            } else if (bluetoothPanel.screen==Screen::Forget) {
                ui.bluetoothTitle="Forget this trainer?";
            }
            if (lastBluetoothMessage!=bluetooth.message) {
                lastBluetoothMessage=bluetooth.message;
                bluetoothNotice=bluetooth.message;
                bluetoothNoticeAt=millis();
            }
            ui.bluetoothDetail=bluetoothReadiness(bluetooth,status);
            if (bluetoothPanel.screen==Screen::Nearby)
                ui.bluetoothDetail=bluetooth.searching || bluetooth.busy ? "Looking for nearby Trainer+ devices" : "Turn to browse · tap to select";
            else if (bluetoothPanel.screen==Screen::Forget)
                ui.bluetoothDetail="You can find it again with Search.";
            else if (!bluetooth.locked && !*bluetooth.trainer) ui.bluetoothDetail="Search to choose a trainer.";
            else if (bluetooth.paused && !*bluetooth.connectedTrainer) ui.bluetoothDetail="Choose Connect to resume.";
            if (bluetoothNotice && *bluetoothNotice && millis()-bluetoothNoticeAt<2200)
                ui.bluetoothDetail=bluetoothNotice;
            btRows=options(bluetoothPanel.screen,bluetooth);
            bluetoothPanel.focus=constrain(bluetoothPanel.focus,0,btRows.count-1);
            for (int i=0;i<3;++i) {
                const int row=bluetoothPanel.focus+i-1;
                if (row>=0 && row<btRows.count) ui.labels[i]=btRows.rows[row].label;
            }
            bluetoothPanel.selectRendered(btRows.rows[bluetoothPanel.focus]);
            bluetoothPanel.dirty=false;
        }
    }
    if (ready_face::isMenuPage(page)) {
        static char audioHint[64];
        if (menu.focus == ready_menu::Item::Complications)
            ui.menuHint = "Show adjustment beside mode";
        else if (menu.focus == ready_menu::Item::Landing)
            ui.menuHint = "Animation at power-on";
        else if (menu.focus == ready_menu::Item::FiendishTheme)
            ui.menuHint = "Mode names and Balor art";
        else if (menu.focus == ready_menu::Item::Rotation)
            ui.menuHint = "Turn the picture to suit the mount";
        else if (menu.focus == ready_menu::Item::SpeakerPower)
            ui.menuHint = reviewPrefs.speakerOn ? "Off stops searching · keeps pairing" : "On reconnects the paired speaker";
        else if (menu.focus == ready_menu::Item::Speaker)
            ui.menuHint = ready_audio::describe(audioHint, sizeof(audioHint));
        else if (menu.focus == ready_menu::Item::RepCounter)
            ui.menuHint = "Through the speaker · warm-ups beep";
        for (int row = 0; row < 3; ++row) {
            const auto item = menu.neighbor(row - 1);
            ui.labels[row] = ready_menu::label(item);
            ready_menu::value(rowValues[row], sizeof(rowValues[row]), item, reviewPrefs, modeView, quickSteps, name);
            ui.values[row] = rowValues[row];
        }
    } else if (page == ready_face::Page::SettingEditor) {
        ui.editorTitle = ready_menu::label(menu.focus);
        menu.draftValue(editorValue, sizeof(editorValue));
        ui.editorValue = editorValue;
        ui.editorToggle = menu.hasSwitch();
        ui.editorOn = menu.draftOn;
        ui.hapticEditor = menu.hasHapticPreview();
        ui.countdownEditor = menu.focus == ready_menu::Item::Countdown;
        ui.stallEditor = menu.focus == ready_menu::Item::Stall;
        if (menu.focus == ready_menu::Item::RepReminder || menu.focus == ready_menu::Item::StopAtTop ||
            ui.countdownEditor || ui.stallEditor)
            ui.dialValue = menu.draft;
        if (ui.countdownEditor) {
            ui.dialMin = 0;  // RC34: Off sits below 1 s.
            ui.dialMax = ready_workout::maxCountdownSeconds;
        } else if (ui.stallEditor) ui.dialMax = ready_workout::maxStallSeconds;
        if (ui.hapticEditor) {
            const char* hint = menu.focus == ready_menu::Item::RepBeats
                ? (reviewPrefs.vibration ? "750 ms buzz per working rep" : "Vibration is off")
                : "Turn for On or Off";
            ui.editorHint = hapticTestStatus ? hapticTestStatus : hint;
        }
        else if (menu.focus == ready_menu::Item::Brightness)
            ui.editorHint = ready_panel::backlightPwm ? "Turn to preview" : "Backlight control unavailable";
        else if (menu.focus == ready_menu::Item::Rotation) ui.editorHint = "Degrees · turn until upright";
        else if (menu.focus == ready_menu::Item::ScreenSleep) ui.editorHint = "Turn for idle timeout";
        else if (menu.focus == ready_menu::Item::Landing)
            ui.editorHint = menu.draftOn ? "2 s at power-on · tap to skip" : "Straight to Home at power-on";
        else if (menu.focus == ready_menu::Item::FiendishTheme)
            ui.editorHint = menu.draftOn ? "Ironforged · Balor Mode" : "Usual names · no Balor art";
        else if (menu.isDuration()) ui.editorHint = "15 s steps · also the rest countdown";
        else if (ui.countdownEditor) ui.editorHint = "Turn for seconds · Off below 1";
        else if (menu.focus == ready_menu::Item::SpeedEnd)
            ui.editorHint = menu.draftOn ? "Ends after 2 reps 20% slower" : "Red ring and one buzz only";
        else if (menu.isVoiceSwitch()) {
            if (menu.focus == ready_menu::Item::ClockVoice && !reviewPrefs.clockMask)
                ui.editorHint = "Clock pages are off";
            else if (!menu.draftOn) ui.editorHint = "Turn to enable";
            else if (previewVoiceWords() == ready_voice::Intent::None) ui.editorHint = "Apply, then reopen to test";
            else if (!microphoneReady) ui.editorHint = "Mic unavailable. Apply to retry";
            else if (voiceTestResult) ui.editorHint = voiceTestResult;
            else ui.editorHint = menu.focus == ready_menu::Item::VoiceStart ? "Test: Start set" :
                                 menu.focus == ready_menu::Item::VoiceStop ? "Test: Stop set" : "Say a clock command";
        }
        else if (ui.stallEditor) ui.editorHint = menu.draft == 0 ? "Trainer handles stalls" : "Seconds of stall before stop";
        else if (menu.focus == ready_menu::Item::RepReminder) ui.editorHint = "Working reps · Off below 1";
        else if (menu.focus == ready_menu::Item::StopAtTop)
            ui.editorHint = menu.draft ? "Ends at the top of this rep" : "Rep target · Off below 1";
        else ui.editorHint = "Turn to choose";
    } else if (onPostSetPage()) {
        // RC33: one page for the summary and the rest countdown.
        const uint32_t nowForRest = ready_link::nowMs();
        ui.twoOverlays = false;
        ui.remainingSeconds = postSet.restRemaining(nowForRest);
        ui.restRemainingMs = postSet.restRemainingMs(nowForRest);
        ui.restTotalMs = postSet.restTotalMs();
        ui.restPulse = postSet.restPulse(nowForRest);
        ui.workingReps = completedSet.working;
        const bool echoSet = completedSet.mode == ready_modes::kEcho;
        if (echoSet) {
            snprintf(title, sizeof(title), "%s", ready_modes::name(completedSet.mode));
        } else {
            char weight[16];
            ready_weight::formatTarget(weight, sizeof(weight), completedSet.targetLb, reviewPrefs.metric);
            snprintf(title, sizeof(title), "%s · %s %s", ready_modes::name(completedSet.mode), weight,
                     ready_weight::unit(reviewPrefs.metric));
        }
        ui.summaryTitle = title;
        const auto& in = completedInsight;
        if (in.shortReps)
            snprintf(summaryReps, sizeof(summaryReps), "working reps · +%u not counted (short)", unsigned(in.shortReps));
        else snprintf(summaryReps, sizeof(summaryReps), "working reps");
        ui.summaryReps = summaryReps;
        size_t used = 0;
        if (in.avgRangePercent >= 0)
            used += snprintf(summaryStats + used, sizeof(summaryStats) - used, "Range %d%%", int(in.avgRangePercent));
        if (in.leftPercent >= 0 && used < sizeof(summaryStats))
            used += snprintf(summaryStats + used, sizeof(summaryStats) - used, "%sL %d / R %d", used ? " · " : "",
                             int(in.leftPercent), 100 - int(in.leftPercent));
        ui.summaryStats = used ? summaryStats : nullptr;
        if (in.speedDropPercent > 0) {
            snprintf(summarySpeed, sizeof(summarySpeed), "Speed \xE2\x88\x92%d%%", int(in.speedDropPercent));
            ui.summarySpeed = summarySpeed;
            ui.summarySpeedWarn = in.speedDropPercent >= ready_insight::notableDropPercent;
        }
        if (!echoSet && in.fullWeightRep > 0)
            snprintf(summaryWeight, sizeof(summaryWeight), "Full weight by rep %d", int(in.fullWeightRep));
        else if (!echoSet && in.fullWeightRep == 0 && completedSet.working)
            snprintf(summaryWeight, sizeof(summaryWeight), "Never reached full weight");
        ui.summaryWeight = summaryWeight[0] ? summaryWeight : nullptr;
        if (completedInterruption) {
            // The interruption reason replaces the result line.
        } else if (completedSet.hasTarget()) {
            char target[16];
            ready_weight::formatTarget(target, sizeof(target), completedSet.targetLb, reviewPrefs.metric);
            snprintf(detail, sizeof(detail), "%lu of %lu reached %s %s / cable",
                     (unsigned long)completedSet.reached, (unsigned long)completedSet.working,
                     target, ready_weight::unit(reviewPrefs.metric));
            const size_t used = strlen(detail);
            if (completedSet.unknown()) snprintf(detail + used, sizeof(detail) - used, " · %lu unknown", (unsigned long)completedSet.unknown());
        } else if (completedSet.mode == ready_modes::kEcho) {
            const int peak = reviewPrefs.metric ? completedSet.peakTenthsKg : completedSet.peakTenthsLb;
            if (peak >= 0) snprintf(detail, sizeof(detail), "Peak %d.%d %s / cable", peak / 10, peak % 10,
                                    ready_weight::unit(reviewPrefs.metric));
            else snprintf(detail, sizeof(detail), "Peak unavailable");
        }
        ui.summaryDetail = completedInterruption ? completedInterruption : detail;
    }
    ui.repCue = repCueVisible;
    ui.repFlash = repFlashVisible;
    ui.targetCue = targetCueVisible;
    ui.stallFlash = stallFlashVisible;
    ui.stallSeconds = reviewPrefs.stallSeconds;
    ready_face::draw(ready_panel::display(), targetLb, status, page, name, colors,
                     quickSteps, modeView, feedback, reps, batteryLevel, ui);
    if (isClockPage()) clockStateOnScreen=ui.clock.state;
}

// RC35: set lock. From the final pickup hold until the set has stopped, the
// knob and stray touches do nothing on Home. End set, the double-tap stop and
// voice Stop still work. Bumps used to change the weight, which cancels a set.
bool setLocked(const ready_reps::View& reps) {
    using ready_reps::Phase;
    if (page != ready_face::Page::Ready) return false;
    return reps.phase == Phase::Countdown || reps.phase == Phase::Starting || reps.phase == Phase::Active ||
           reps.phase == Phase::Stopping ||
           (reps.phase == Phase::Idle && reps.armed && reps.pickupPrompt == ready_reps::PickupPrompt::Settle);
}

// RC35: a double tap anywhere stops a starting or running set.
constexpr uint32_t kDoubleTapMs = 450;
constexpr int kDoubleTapSlop = 90;
uint32_t lastLockedTapMs = 0;
int lastLockedTapX = 0, lastLockedTapY = 0;

void handleTap(int x, int y, ReadyLinkStatus);

void handleLockedTap(int x, int y, ReadyLinkStatus status, const ready_reps::View& reps) {
    using ready_reps::Phase;
    const uint32_t now = millis();
    const bool stoppable = reps.phase == Phase::Countdown || reps.phase == Phase::Starting || reps.phase == Phase::Active;
    if (stoppable && lastLockedTapMs && now - lastLockedTapMs <= kDoubleTapMs &&
        abs(x - lastLockedTapX) <= kDoubleTapSlop && abs(y - lastLockedTapY) <= kDoubleTapSlop) {
        lastLockedTapMs = 0;
        if (readyLinkEndCount(reps.phase)) {
            ready_haptic::pulse(reviewPrefs.vibration);
            if (Serial) Serial.println("Double-tap stop");
        }
        return;
    }
    lastLockedTapMs = now;
    lastLockedTapX = x;
    lastLockedTapY = y;
    // Only the End set button (and Retry stop) act on a single tap.
    ready_face::Extras hit;
    const auto action = ready_face::actionAt(x, y, page, modeView, reps, hit);
    if (action == ready_face::Action::Back || action == ready_face::Action::RetryStop) handleTap(x, y, status);
}

void customColorBack() {
    saveFailed = false;
    if (customEditor.back()) page = ready_face::Page::LedPicker;
    customPlayAt = millis();
}

void handleTap(int x, int y, ReadyLinkStatus) {
    const auto reps = readyLinkReps();
    if (page == ready_face::Page::Ready &&
        (ready_face::lastReps.phase != reps.phase ||
         (reps.returningToDeck() && ready_face::showRetryAtHome(ready_face::lastReps.deckStatus) !=
                                    ready_face::showRetryAtHome(reps.deckStatus)))) return;
    ready_face::Extras hit;
    hit.editorToggle = page == ready_face::Page::SettingEditor && menu.hasSwitch();
    hit.hapticEditor = page == ready_face::Page::SettingEditor && menu.hasHapticPreview();
    addCustomColor(hit);
    auto action = ready_face::actionAt(x, y, page, modeView, reps, hit);
    if (isClockPage() && action==ready_face::Action::None) { clockTouch(x,y,false); return; }
    if (action == ready_face::Action::SelectSetting) {
        using ready_menu::Item;
        switch (menu.focus) {
            case Item::VoiceControl:
                menu.focus = Item::VoiceStart;
                page = ready_face::Page::VoiceOptions;
                return;
            case Item::MachineDiagnostics:
                page = ready_face::Page::MachineDiagnostics;
                return;
            case Item::FirmwareVersion:
                page = ready_face::Page::FirmwareVersion;
                return;
            case Item::Bluetooth: action = ready_face::Action::OpenBluetooth; break;
            case Item::LedColor: action = ready_face::Action::OpenPicker; break;
            case Item::WeightTurning: action = ready_face::Action::ToggleSteps; break;
            case Item::Speaker:
                page = ready_face::Page::Speaker;  // RC36: Pair, Disconnect and Volume.
                return;
            case Item::ClockPages:
                menu.clockCursor = 0;
                page = ready_face::Page::ClockVisibility;
                return;
            case Item::TrainingModes: action = ready_face::Action::OpenModeVisibility; break;
            case Item::Complications: action = ready_face::Action::ToggleComplications; break;
            default: break;
        }
    }
    if (page == ready_face::Page::Ready &&
        (action == ready_face::Action::OpenModePicker || action == ready_face::Action::OpenPerRep ||
         action == ready_face::Action::OpenEccentric) && !readyLinkTryBrowse()) return;
    switch (action) {
        case ready_face::Action::OpenBluetooth:
            if (page==ready_face::Page::Bluetooth) { bluetoothBack(); return; }
            if (reps.phase != ready_reps::Phase::Idle && !reps.returningToDeck()) {
                // During a live set, keep End and Retry in place.
                inspectConnection=!inspectConnection;
                return;
            }
            if (page==ready_face::Page::Ready && !readyLinkTryBrowse()) return;
            bluetoothOrigin=page;
            bluetoothPanel.clearWatch();
            bluetoothPanel.open(ready_bluetooth_ui::Screen::Controls);
            lastBluetoothMessage=readyLinkPairing().message;
            bluetoothNotice=nullptr;
            page=ready_face::Page::Bluetooth;
            dialResponse={};
            return;
        case ready_face::Action::BluetoothPrevious: moveBluetooth(-1); return;
        case ready_face::Action::BluetoothNext: moveBluetooth(1); return;
        case ready_face::Action::BluetoothChoose: chooseBluetooth(); return;
        case ready_face::Action::BluetoothBack: bluetoothBack(); return;
        case ready_face::Action::SelectSetting:
            menu.begin(reviewPrefs, modeView.countdownSeconds, modeView.countdownEnabled);
            hapticTestStatus = nullptr;
            if (menu.isVoiceSwitch()) {
                ++voiceTestGeneration;
                voiceTestResult = nullptr;
            }
            page = ready_face::Page::SettingEditor;
            break;
        case ready_face::Action::PreviousSetting: menu.move(-1); break;
        case ready_face::Action::NextSetting: menu.move(1); break;
        case ready_face::Action::ToggleEditor: menu.toggle(); break;
        case ready_face::Action::SpeakerPair:
            // RC37: Pair also turns Speaker Bluetooth on (the chip does the same).
            if (!reviewPrefs.speakerOn && storageReady && settings.putBool("speaker-on", true)) reviewPrefs.speakerOn = true;
            ready_audio::pair();
            return;
        case ready_face::Action::SpeakerDisconnect: ready_audio::disconnect(); return;
        case ready_face::Action::TestVibration: {
            const bool beat = menu.focus == ready_menu::Item::RepBeats;
            const bool enabled = menu.draftOn && (!beat || reviewPrefs.vibration);
            hapticTestStatus = ready_haptic::message(ready_haptic::preview(enabled));
            if (Serial) Serial.printf("Vibration test: %s\r\n", hapticTestStatus);
            return;
        }
        case ready_face::Action::DismissOverlay:
            closePostSet();
            return;
        case ready_face::Action::OpenSettings:
            openMenuFromHome(ready_menu::Group::Settings);
            return;
        case ready_face::Action::OpenModePicker:
            modeView.cursor = modeView.selected;
            page = ready_face::Page::ModePicker;
            break;
        case ready_face::Action::OpenModeVisibility:
            modeView.cursor = modeView.selected;
            page = ready_face::Page::ModeVisibility;
            break;
        case ready_face::Action::ToggleClockPage: {
            // RC35: the third row is Timer favorites (was Show timer presets).
            if (menu.clockCursor == 2) {
                const bool next = !reviewPrefs.timerPresets;
                saveFailed = !storageReady || !settings.putBool("timer-presets", next);
                if (!saveFailed) reviewPrefs.timerPresets = next;
                break;
            }
            const int mask = reviewPrefs.clockMask ^ (1 << menu.clockCursor);
            saveFailed = !storageReady || settings.putInt("clock-mask", mask) != sizeof(int32_t);
            if (!saveFailed) {
                const bool hadVoice = reviewPrefs.anyVoice();
                reviewPrefs.clockMask = mask;
                ++clockVoiceGeneration;
                if (hadVoice != reviewPrefs.anyVoice()) applyVoiceSetting(false);
            }
            break;
        }
        case ready_face::Action::ToggleMode:
            if (modeView.toggleVisible()) saveModes();
            break;
        case ready_face::Action::OpenPicker:
            previewScheme = selectedScheme >= 0 ? selectedScheme : 0;
            page = ready_face::Page::LedPicker;
            break;
        case ready_face::Action::OpenCustom:
            customEditor.begin(customColor);
            page = ready_face::Page::CustomColor;
            break;
        case ready_face::Action::CustomSteady: customEditor.turn(-1); break;
        case ready_face::Action::CustomRotating: customEditor.turn(1); break;
        case ready_face::Action::CustomFirst: customEditor.change(0); break;
        case ready_face::Action::CustomSecond: customEditor.change(1); break;
        case ready_face::Action::CustomThird: customEditor.change(2); break;
        case ready_face::Action::OpenPerRep:
            editorOrigin = page;
            modeView.draft = modeView.perRepKg();
            page = ready_face::Page::PerRepEditor;
            break;
        case ready_face::Action::OpenEccentric:
            editorOrigin = page;
            modeView.draft = modeView.eccentricPercent;
            page = ready_face::Page::EccentricEditor;
            break;
        case ready_face::Action::Back:
            if (page == ready_face::Page::Ready && reps.source != ready_reps::Source::Idle) {
                readyLinkEndCount(reps.phase);
            } else if (page == ready_face::Page::VoiceOptions) {
                menu.focus = ready_menu::Item::VoiceControl;
                page = menuPage();
            } else if (ready_face::isValueEditor(page))
                page = editorOrigin;
            else if (page == ready_face::Page::Speaker) {
                // RC36: keep the volume chosen on this page.
                if (storageReady) settings.putInt("speaker-volume", reviewPrefs.speakerVolume);
                page = menuPage();
            }
            else if (page == ready_face::Page::CustomColor) customColorBack();
            else if (isMenuDetail(page))
                page = menuPage();
            else
                page = ready_face::Page::Ready;
            break;
        case ready_face::Action::Apply:
            if (page == ready_face::Page::SettingEditor && menu.focus == ready_menu::Item::Countdown) {
                // RC34: one dial, Off at 0. Off keeps the last seconds.
                const bool on = menu.draft > 0;
                const int seconds = on ? menu.draft : modeView.countdownSeconds;
                const int stored = ready_workout::storedCountdown(seconds, on);
                saveFailed = !storageReady || settings.putInt("start-delay", stored) != sizeof(int32_t);
                if (!saveFailed) {
                    modeView.countdownSeconds = seconds;
                    modeView.countdownEnabled = on;
                    page = menuPage();
                }
                break;
            }
            if (page == ready_face::Page::SettingEditor) {
                auto candidate = reviewPrefs;
                menu.apply(candidate);
                const bool previewOk = menu.focus != ready_menu::Item::Brightness ||
                                       ready_panel::setBrightness(candidate.brightness);
                if (menu.focus == ready_menu::Item::RepBeats)
                    saveFailed = !storageReady || !settings.putBool("rep-beats", candidate.repBeats);
                else if (menu.focus == ready_menu::Item::Rotation)
                    saveFailed = !storageReady || settings.putInt("rotation-15", candidate.rotation) != sizeof(int32_t);
                else if (menu.focus == ready_menu::Item::ScreenSleep)
                    saveFailed = !storageReady || settings.putInt("screen-sleep", candidate.sleepSeconds) != sizeof(int32_t);
                else if (menu.focus == ready_menu::Item::Stall)
                    saveFailed = !storageReady || settings.putInt("stall-delay", candidate.stallSeconds) != sizeof(int32_t);
                else if (menu.isVoiceSwitch() || menu.isClockSwitch())
                    saveFailed = !storageReady || !menu.saveVoiceOrClockSwitch(settings, candidate);
                else if (menu.focus == ready_menu::Item::WeightGauge)
                    saveFailed = !storageReady || !settings.putBool("weight-gauge", candidate.weightGauge);
                else if (menu.focus == ready_menu::Item::Landing)   // RC37
                    saveFailed = !storageReady || !settings.putBool("landing", candidate.landing);
                else if (menu.focus == ready_menu::Item::FiendishTheme) {  // RC37
                    saveFailed = !storageReady || !settings.putBool("fiendish", candidate.fiendish);
                    if (!saveFailed) ready_modes::setFiendishTheme(candidate.fiendish);
                }
                else if (menu.focus == ready_menu::Item::SpeakerPower) {  // RC37
                    saveFailed = !storageReady || !settings.putBool("speaker-on", candidate.speakerOn);
                    if (!saveFailed) ready_audio::setPower(candidate.speakerOn);
                }
                else if (menu.focus == ready_menu::Item::StopAtTop)
                    saveFailed = !storageReady || settings.putInt("stop-at-top", candidate.stopAtTop) != sizeof(int32_t);
                else if (menu.focus == ready_menu::Item::RepCounter)
                    saveFailed = !storageReady || settings.putInt("rep-counter", candidate.repCounter) != sizeof(int32_t);
                else if (menu.focus == ready_menu::Item::SpeedEnd)
                    saveFailed = !storageReady || !settings.putBool("speed-auto-end", candidate.speedAutoEnd);
                else
                    saveFailed = !previewOk || !storageReady || !candidate.save(settings);
                if (!saveFailed) {
                    reviewPrefs = candidate;
                    if (menu.isVoiceSwitch())
                        applyVoiceSetting(false);
                    page = menuPage();
                }
                break;
            }
            if (ready_face::isValueEditor(page)) {
                if (page == ready_face::Page::PerRepEditor) modeView.setPerRepKg(modeView.draft);
                else modeView.eccentricPercent = modeView.draft;
                saveModes();
                page = editorOrigin;
                break;
            }
            if (page == ready_face::Page::ModePicker) {
                modeView.selected = modeView.cursor;
                saveModes();
                page = ready_face::Page::Ready;
                break;
            }
            if (page == ready_face::Page::CustomColor) {
                if (customEditor.next()) finishCustomColor();
                customPlayAt = millis();
                break;
            }
            if (previewScheme == custom_color::listIndex && !customColor.set) {
                customEditor.begin(customColor);
                page = ready_face::Page::CustomColor;
                break;
            }
            selectedScheme = previewScheme;
            saveLedChoice(selectedScheme);
            queueSelectedLed();
            page = menuPage();
            break;
        case ready_face::Action::ToggleComplications:
            modeView.showComplications = !modeView.showComplications;
            saveModes();
            break;
        case ready_face::Action::ToggleSteps:
            quickSteps = !quickSteps;
            saveFailed = !storageReady || !settings.putBool("quick-steps", quickSteps);
            break;
        case ready_face::Action::RetryStop:
            readyLinkRetryStop();
            break;
        case ready_face::Action::None:
            return;
    }
    publishWorkoutSelection();
    readyLinkEnablePickup(page == ready_face::Page::Ready);
    dialResponse = {};
}

void handleSwipe(touch_retry::Kind kind) {
    using touch_retry::Kind;
    if (isClockPage()) {
        if ((page==ready_face::Page::Timer && kind==Kind::Down) ||
            (page==ready_face::Page::Stopwatch && kind==Kind::Up)) {
            page=ready_face::Page::Ready;
            ++clockVoiceGeneration;
            // Show Home as soon as the swipe crosses its threshold. Re-arm
            // trainer pickup on finger-up, as on a release-only swipe.
            clockReturnHeld=touch_retry::contactHeld();
            if (!clockReturnHeld) readyLinkEnablePickup(true);
        }
    } else if (page==ready_face::Page::Ready && (kind==Kind::Up || kind==Kind::Down)) {
        const auto destination = kind==Kind::Up ? ready_face::Page::Timer : ready_face::Page::Stopwatch;
        if (!(reviewPrefs.clockMask & ready_face::clockBit(destination)) || !readyLinkTryBrowse(true)) return;
        page=destination;
        ++clockVoiceGeneration;
        previousClockTurn=0;
        clockDirty=true;
    } else if (page == ready_face::Page::ClockVisibility && (kind == Kind::Up || kind == Kind::Down)) {
        menu.clockCursor = (menu.clockCursor + (kind == Kind::Up ? 1 : 2)) % 3;
    } else if (page == ready_face::Page::CustomColor) {
        if (kind == Kind::Right) customColorBack();
    } else if (isMenuDetail(page) && kind == Kind::Right) {
        page = menuPage();
    } else if (page == ready_face::Page::Bluetooth) {
        if (kind == Kind::Right) bluetoothBack();
        else if (kind == Kind::Up || kind == Kind::Down) moveBluetooth(kind == Kind::Up ? 1 : -1);
    } else if (page == ready_face::Page::Ready && (kind == Kind::Left || kind == Kind::Right)) {
        openMenuFromHome(kind == Kind::Right ? ready_menu::Group::Training : ready_menu::Group::Settings);
    } else if (ready_face::isMenuPage(page)) {
        if (page == ready_face::Page::VoiceOptions && kind == Kind::Right) {
            menu.focus = ready_menu::Item::VoiceControl;
            page = menuPage();
        } else if ((page == ready_face::Page::Training && kind == Kind::Left) ||
            (page == ready_face::Page::Settings && kind == Kind::Right)) {
            page = ready_face::Page::Ready;
            readyLinkEnablePickup(true);
        } else if (kind == Kind::Up || kind == Kind::Down) {
            menu.move(kind == Kind::Up ? 1 : -1);
        }
    }
    dialResponse = {};
}

const char* linkText(ReadyLinkStatus status) {
    switch (status) {
        case ReadyLinkStatus::Searching: return "Searching";
        case ReadyLinkStatus::Connecting: return "Connecting";
        case ReadyLinkStatus::Connected: return "Connected";
        case ReadyLinkStatus::Unavailable: return "Unavailable (retrying)";
    }
    return "Unknown";
}

// RC37: the power-on landing animation. It plays while the trainer link
// starts on the other core, then holds its last frame until the trainer
// connects (3 s at most). A tap or a knob turn skips it, and that tap or turn
// is used up here so it cannot change anything on Home. A stop left pending
// by a reset during a set skips it at once.
void playLanding() {
    auto& lcd = ready_panel::display();
    auto write = [&lcd](int x, int y, int w, int h, uint16_t* pixels) { ready_tilt::write(lcd, x, y, pixels, w, h); };
    landing::State shown;
    ready_panel::settle();
    int lit = 0;
    const uint32_t start = millis();
    bool skipped = false;
    int direction;
    uint32_t stamp;
    for (;;) {
        if (encoderReady && rotary::next(direction, stamp)) skipped = true;
        touch_retry::Event event;
        if (touchBusReady && (touch_retry::nextEvent(event) || touch_retry::contactHeld())) skipped = true;
        if (skipped || readyLinkReps().bootStopPending) break;
        const uint32_t elapsed = millis() - start;
        if (elapsed >= landing::animationMs) {
            if (readyLinkStatus() == ReadyLinkStatus::Connected || elapsed >= landing::holdUntilMs) break;
            delay(10);
            continue;
        }
        const int frame = std::min<int>(landing::frameCount - 1, elapsed / landing::frameMs);
        shown = landing::show(frame, shown, ready_face::transferPixels, ready_face::transferCapacity, write);
        ready_tilt::flush(lcd, ready_face::transferPixels, ready_face::transferCapacity);
        if (lit < 256) {  // V1.1: raise the backlight over the first, nearly black frames.
            lit = std::min(256, (frame + 1) * 64);
            ready_panel::light(lit);
        }
        const uint32_t nextFrame = start + uint32_t(frame + 1) * landing::frameMs;
        while (int32_t(nextFrame - millis()) > 0 && !(encoderReady && uxQueueMessagesWaiting(rotary::detail::turns)))
            delay(1);
    }
    if (!skipped) return;
    // Let the finger lift and the knob settle before Home takes input.
    const uint32_t limit = millis() + 1500;
    touch_retry::Event event;
    while (touchBusReady && touch_retry::contactHeld() && int32_t(limit - millis()) > 0) {
        touch_retry::nextEvent(event);
        delay(5);
    }
    for (uint32_t quiet = millis(); millis() - quiet < 200 && int32_t(limit - millis()) > 0; delay(5))
        while (encoderReady && rotary::next(direction, stamp)) quiet = millis();
    if (Serial) Serial.println("Landing skipped");
}

void setup() {
    ready_panel::dark();  // V1.1: no light until there is a picture to show.
    Serial.begin(115200);
    storageReady = settings.begin("ready-dial", false);
    if (storageReady) {
        reviewPrefs.load(settings);
        ready_modes::setFiendishTheme(reviewPrefs.fiendish);  // RC37
        for (int i=0;i<3;++i) {
            const int saved=settings.getInt(ready_clocks::presetKeys[i],ready_clocks::defaults[i]);
            if (saved>=ready_clocks::minSeconds && saved<=ready_clocks::maxSeconds)
                toolClocksState.presets[i]=saved;
        }
        const int stored = settings.getInt("start-delay", ready_workout::storedCountdown(ready_workout::defaultCountdownSeconds, false));
        ready_workout::restoreCountdown(stored, modeView.countdownSeconds, modeView.countdownEnabled);
        modeView.firstLoadCheck = !settings.getBool("load-verified", false);
        savedTargetCode = settings.getInt("target-grid-v2", 0);
        if (savedTargetCode) {
            targetLb = ready_weight::restore(savedTargetCode, 0);
        } else {
            targetLb = ready_weight::migrateTarget(settings.getInt("target-grid", 0),
                                                   settings.getInt("target-lb", 0));
        }
        quickSteps = settings.getBool("quick-steps", false);
        modeView.showComplications = settings.getBool("show-comp", false);
        savedComplications = modeView.showComplications;
        modeView.restore(settings.getInt("mode-state", savedModes));
        savedModes = modeView.packed();
        modeView.restoreOptions(settings.getInt("set-options", savedOptions));
        savedOptions = modeView.optionsPacked();
        restoreLedChoice();
    }
    panelReady = ready_panel::begin(reviewPrefs.brightness, reviewPrefs.rotation);
    touch_retry::setRotation(ready_panel::rotation);
    const bool showLanding = panelReady && reviewPrefs.landing;  // RC37
    if (panelReady && !showLanding) {
        ready_face::begin(ready_panel::display());
        drawReady(ReadyLinkStatus::Searching, readyLinkLedStatus(), {});
        ready_panel::light();
    }
    encoderReady = rotary::begin();
    touchBusReady = touch_retry::begin();
    if (touchBusReady) ready_haptic::begin();
    readyLinkSetVoice(reviewPrefs.voiceStart, reviewPrefs.voiceStop, false);
    publishWorkoutSelection();
    readyLinkEnablePickup(!showLanding);  // RC37: no pickup until Home is showing.
    readyLinkBegin();
    ready_audio::begin(reviewPrefs.speakerVolume, reviewPrefs.speakerOn);  // Optional speaker chip; harmless when absent.
    if (showLanding) {
        playLanding();
        ready_face::begin(ready_panel::display());
        drawReady(readyLinkStatus(), readyLinkLedStatus(), readyLinkReps());
        ready_panel::light();  // A skipped landing may not have reached full brightness.
        readyLinkEnablePickup(true);
    }
    if (reviewPrefs.anyVoice()) applyVoiceSetting(true);
    screenIdle.activity(millis());
    // RC31: ESP-SR runs its speech detector on this core at priority 5, above
    // the Arduino loop (1). While voice control listens (sets, Stopwatch, Timer),
    // it could hold the screen and dial for tens of milliseconds at a time.
    // The loop sleeps 2 ms every pass, so the recognizer still gets the core
    // between frames; the screen just goes first.
    vTaskPrioritySet(nullptr, 6);
}

// At most one sample per second on an open USB console. Formatting runs on
// the UI task after releasing the BLE lock. Open the console before pickup
// to capture the request, the actual wire fields and the trainer's replies.
void serviceSetTrace(bool justOpened) {
    static uint32_t lastPoll = 0, lastSet = 0;
    static ready_reps::Phase lastPhase = ready_reps::Phase::Idle;
    static ready_set_trace::Write lastWrite = ready_set_trace::Write::Waiting;
    const uint32_t pollAt = ready_link::nowMs();
    if (justOpened) {
        readyLinkEnableUsbTrace(true);
        lastSet = 0;
        lastWrite = ready_set_trace::Write::Waiting;
    } else if (pollAt - lastPoll < 1000) {
        return;
    }
    lastPoll = pollAt;
    const auto sample = readyLinkUsbTrace();
    const uint32_t now = ready_link::nowMs();
    if (!sample.set) return;
    const bool newSet = sample.set != lastSet;
    if ((newSet || sample.write != lastWrite) && sample.write != ready_set_trace::Write::Waiting) {
        const auto& req = sample.requested;
        Serial.printf("Set start | set=%lu mode=%s request-lb/cable=%.2f request-cal=%d echo-level=%d eccentric-pct=%d "
                      "opcode=0x%02x wire-ROM=%d,%d wire-kg/cable=%.3f write=%s\r\n",
                      static_cast<unsigned long>(sample.set), ready_modes::name(req.mode), req.targetLb,
                      ready_workout::calibrationReps, req.echoLevel, req.eccentricPercent, static_cast<unsigned>(sample.opcode),
                      sample.romA, sample.romB, static_cast<double>(sample.wireKg),
                      sample.write == ready_set_trace::Write::Acknowledged ? "acknowledged" : "unconfirmed");
    }
    if (newSet || lastPhase != sample.phase || sample.phase == ready_reps::Phase::Active) {
        Serial.printf("Set trace | set=%lu t-ms=%lu phase=%s display=%lu/%lu work=%lu rep-msg=%lu",
                      static_cast<unsigned long>(sample.set), static_cast<unsigned long>(now),
                      ready_set_trace::phaseName(sample.phase), static_cast<unsigned long>(sample.warmup),
                      static_cast<unsigned long>(sample.goal), static_cast<unsigned long>(sample.working),
                      static_cast<unsigned long>(sample.repMessages));
        if (sample.repMessages) {
            const auto& raw = sample.raw;
            Serial.printf(" format=%s top=%lu down=%lu", raw.legacy ? "legacy" : "modern",
                          static_cast<unsigned long>(raw.top), static_cast<unsigned long>(raw.down));
            if (!raw.legacy)
                Serial.printf(" raw-cal=%lu/%lu raw-work=%lu", static_cast<unsigned long>(raw.warmup),
                              static_cast<unsigned long>(raw.warmupTarget), static_cast<unsigned long>(raw.working));
            Serial.printf(" rep-age-ms=%lu", static_cast<unsigned long>(now - sample.repAt));
        }
        if (sample.haveMonitor)
            Serial.printf(" position-mm-L/R=%d,%d load-kg-L/R=%.2f,%.2f monitor-age-ms=%lu",
                          sample.pos.leftMm, sample.pos.rightMm, sample.leftCentiKg / 100.0,
                          sample.rightCentiKg / 100.0, static_cast<unsigned long>(now - sample.monitorAt));
        Serial.println();
    }
    lastSet = sample.set;
    lastPhase = sample.phase;
    lastWrite = sample.write;
}

void loop() {
    static bool traceClockInput = false;
    const uint32_t loopStartedUs = traceClockInput ? micros() : 0;
    {
        // RC31 speed log: the longest time between two passes of this loop
        // while the screen is awake is the longest the dial ignored input.
        static uint32_t lastPassMs = 0;
        const uint32_t passMs = millis();
        if (lastPassMs && !ready_panel::sleeping) ready_perf::noteLoopGap(passMs - lastPassMs);
        lastPassMs = passMs;
    }
    advanceClocks(millis());
    ready_audio::service(millis());
    const bool wasAsleep = ready_panel::sleeping;
    const int lastBattery = batteryLevel;
    batteryLevel = battery.poll(millis());  // V1.1: a stage, not a percentage
    const double oldTarget = targetLb;
    const int oldEchoLevel = modeView.echoLevel;
    const auto oldPage = page;
    const bool wasInspecting = inspectConnection;
    const int oldCountdown = modeView.countdownSeconds;
    const bool wasCountdownEnabled = modeView.countdownEnabled;
    const bool oldFirstCheck = modeView.firstLoadCheck;
    const bool oldQuickSteps = quickSteps;
    const bool oldComplications = modeView.showComplications;
    const bool oldSaveFailed = saveFailed;
    const bool oldModeSaveFailed = modeSaveFailed;
    const int oldModes = modeView.packed();
    const int oldOptions = modeView.optionsPacked();
    const int oldDraft = modeView.draft;
    const int oldModeCursor = modeView.cursor;
    const int oldPreview = previewScheme;
    const auto oldCustom = customEditor;
    const auto oldMenuItem = menu.focus;
    const int oldMenuDraft = menu.draft;
    const int oldClockCursor = menu.clockCursor;
    const bool oldTimerFavorites = reviewPrefs.timerPresets;
    const int oldClockMask = reviewPrefs.clockMask;
    const bool oldMenuToggle = menu.draftOn;
    const char* previousHapticStatus = hapticTestStatus;
    const char* previousVoiceTest = voiceTestResult;
    const bool wasMicrophoneReady = microphoneReady;
    const bool oldRepCue = repCueVisible, oldTargetCue = targetCueVisible, oldRepFlash = repFlashVisible;
    static bool lastRestPulse = false;
    const bool restPulseNow = onPostSetPage() && postSet.restPulse(ready_link::nowMs());
    const bool restPulseChanged = restPulseNow != lastRestPulse;
    lastRestPulse = restPulseNow;
    const bool wasFlashingStall = stallFlashVisible;
    static unsigned lastRemaining = 0;
    // One continuous wake turn must not change a selection, even if its
    // detents arrive on both sides of the first frame after waking.
    constexpr uint32_t wakeTurnGapUs = 180000;
    static bool wakeTurn = false;
    static uint32_t lastWakeTurnUs = 0;
    bool turned = false;
    uint32_t firstDetentUs = 0;
    int direction;
    uint32_t stamp;
    while (rotary::next(direction, stamp)) {
        if (traceClockInput && !turned) firstDetentUs = stamp;
        turned = true;
        if (wakeTurn && stamp - lastWakeTurnUs >= wakeTurnGapUs) wakeTurn = false;
        if (wasAsleep || wakeTurn) {
            wakeTurn = true;
            lastWakeTurnUs = stamp;
            dialResponse = {};
            continue;
        }
        if (isClockPage()) {
            if (page==ready_face::Page::Timer) turnTimer(direction,stamp);
            else if (toolClocksState.scrollLaps(direction)) clockDirty=true;
            continue;
        }
        // Every click counts while turning around a color ring.
        if (page == ready_face::Page::CustomColor && (customEditor.step == custom_color::Step::Color ||
                                                      customEditor.step == custom_color::Step::Shade)) {
            customEditor.turn(direction);
            continue;
        }
        const bool selector = page != ready_face::Page::Ready || modeView.selected == ready_modes::kEcho;
        if (selector && !dialResponse.acceptSelection(direction, stamp, millis())) continue;
        if (page == ready_face::Page::Bluetooth) {
            moveBluetooth(direction);
            continue;
        }
        if (ready_face::isMenuPage(page)) {
            menu.move(direction);
            continue;
        }
        if (page == ready_face::Page::SettingEditor) {
            menu.turn(direction);
            if (oldMenuToggle != menu.draftOn) hapticTestStatus = nullptr;
            continue;
        }
        if (onPostSetPage()) {
            postSet.adjustRest(ready_link::nowMs(), direction);  // RC33: turn adjusts rest on the merged page.
            continue;
        }
        if (ready_face::isValueEditor(page)) {
            if (page == ready_face::Page::PerRepEditor)
                modeView.draft = constrain(modeView.draft + direction, -3, 3);
            else
                modeView.draft = constrain(modeView.draft + 10 * direction, 100, 130);
            continue;
        }
        if (page == ready_face::Page::CustomColor) {
            customEditor.turn(direction);
            continue;
        }
        if (page == ready_face::Page::LedPicker) {
            previewScheme = (previewScheme + direction + kSchemeCount) % kSchemeCount;
            continue;
        }
        if (page == ready_face::Page::ClockVisibility) {
            menu.clockCursor = (menu.clockCursor + (direction > 0 ? 1 : 2)) % 3;
            continue;
        }
        if (page == ready_face::Page::Speaker) {
            // RC36: AirPods have no volume buttons; the dial sets it. Saved on Back.
            reviewPrefs.speakerVolume = constrain(reviewPrefs.speakerVolume + 5 * direction, 0, 100);
            ready_audio::setVolume(reviewPrefs.speakerVolume);
            continue;
        }
        if (page == ready_face::Page::ModePicker || page == ready_face::Page::ModeVisibility) {
            const int choices = page == ready_face::Page::ModePicker ? modeView.mask : ready_modes::kAll;
            modeView.cursor = modeView.next(modeView.cursor, direction, choices);
            continue;
        }
        if (page != ready_face::Page::Ready) continue;
        const auto reps = readyLinkReps();
        if (reps.source != ready_reps::Source::Idle && !reps.returningToDeck()) continue;
        if (setLocked(reps)) continue;  // RC35: no weight changes from pickup to stop.
        if (modeView.selected == ready_modes::kEcho) {
            modeView.echoLevel = constrain(modeView.echoLevel + direction, 0, ready_modes::kLevelCount - 1);
            modeChangedAt = millis();
            continue;
        }
        targetLb = dialResponse.nextWeight(targetLb, direction, stamp, quickSteps, reviewPrefs.metric);
        lastInputMs = millis();
    }
    if (wakeTurn && !turned && micros() - lastWakeTurnUs >= wakeTurnGapUs) wakeTurn = false;
    if (oldTarget != targetLb || oldEchoLevel != modeView.echoLevel) publishWorkoutSelection();
    const uint32_t idleMs = millis() - lastInputMs;
    if (idleMs >= 1000) dialResponse.clearWeightRun();
    if (modeView.packed() == savedModes && modeView.optionsPacked() == savedOptions &&
        modeView.showComplications == savedComplications) modeSaveFailed = false;
    else if (storageReady && millis() - modeChangedAt >= kSaveDelayMs)
        saveModes();
    const int targetCode = ready_weight::pack(targetLb);
    if (storageReady && targetCode != savedTargetCode && idleMs >= kSaveDelayMs) {
        if (settings.putInt("target-grid-v2", targetCode) == sizeof(int32_t)) {
            savedTargetCode = targetCode;
        } else {
            lastInputMs = millis(); // Space out retries if flash storage is busy.
        }
    }

    static ReadyLinkStatus lastStatus = ReadyLinkStatus::Searching;
    static ReadyLedStatus lastLedStatus = ReadyLedStatus::Unset;
    static bool consoleOpen = false;
    const ReadyLinkStatus status = readyLinkStatus();
    static bool wakeContact = false;
    static bool heldContact = false;
    static ready_face::Page contactPage;
    static ready_reps::Phase contactPhase;
    static bool contactRetryAtHome;
    static ready_clocks::State clockAtContact;
    touch_retry::Event input{};
    touch_retry::PageSwipes early;
    const auto& shownReps = ready_face::lastReps;
    if (!wasAsleep && page==ready_face::Page::Ready && shownReps.phase==ready_reps::Phase::Idle &&
        shownReps.source==ready_reps::Source::Idle && !shownReps.bootStopPending) {
        early.up=reviewPrefs.clockMask & ready_menu::timerBit;
        early.down=reviewPrefs.clockMask & ready_menu::stopwatchBit;
    } else if (isClockPage()) {
        early.up=page==ready_face::Page::Stopwatch;
        early.down=page==ready_face::Page::Timer;
    }
    const bool gesture = touch_retry::nextEvent(input,page==ready_face::Page::Timer &&
                                                reviewPrefs.timerPresets && editableTimer(),early);
    const bool touching = touch_retry::contactActive();
    const bool tracePress = traceClockInput && isClockPage() && touching && !heldContact;
    const auto contactReps = readyLinkReps();
    if (clockReturnHeld && !touch_retry::contactHeld()) {
        clockReturnHeld=false;
        if (page==ready_face::Page::Ready && contactReps.phase==ready_reps::Phase::Idle)
            readyLinkEnablePickup(true);
    }
    if (touching && !heldContact) {
        contactPage = page;
        if (isClockPage()) clockAtContact=displayedClockState();
        contactPhase = ready_face::lastReps.phase;
        contactRetryAtHome = ready_face::showRetryAtHome(ready_face::lastReps.deckStatus);
    }
    // A reconnect, overlay timeout or workout event can replace the screen
    // while a finger is down. Its release belongs to the original screen.
    const bool sameScreen = !gesture || !heldContact ||
        (contactPage == page && (!isClockPage() || clockAtContact==displayedClockState()) && (page != ready_face::Page::Ready ||
         (contactPhase == contactReps.phase && (!contactReps.returningToDeck() ||
          contactRetryAtHome == ready_face::showRetryAtHome(contactReps.deckStatus)))));
    if (wasAsleep && touching) wakeContact = true;
    if (gesture && panelReady && !wasAsleep && !wakeContact && sameScreen) {
        if (input.kind==touch_retry::Kind::Hold && page==ready_face::Page::Timer) clockTouch(input.x,input.y,true);
        else {
            const auto lockReps = readyLinkReps();
            if (setLocked(lockReps)) {
                if (input.kind == touch_retry::Kind::Tap) handleLockedTap(input.x, input.y, status, lockReps);
            } else if (input.kind == touch_retry::Kind::Tap) handleTap(input.x, input.y, status);
            else handleSwipe(input.kind);
        }
    }
    heldContact = touching;
    if (!touching) wakeContact = false;
    serviceVoiceCommands();
    readyLinkSetEndOptions(reviewPrefs.stopAtTop, reviewPrefs.speedAutoEnd);  // RC34
    // RC35: RC34 let the speech detector run ahead of the screen on clock
    // pages. That brought back RC31's swipe and digit lag, and the better
    // recognition came from the two-word phrases. The screen goes first again.
    static ready_reps::View lastReps;
    // RC31 speed log: a rep that arrives before this snapshot is on screen
    // once this pass finishes drawing.
    const uint32_t repSeqBeforeSnapshot = ready_perf::currentRepSeq();
    auto reps = readyLinkReps();
    if (collectFinishedSet()) reps = readyLinkReps();
    if (status != ReadyLinkStatus::Connected && reps.source == ready_reps::Source::Motion) {
        readyLinkEndCount(reps.phase);
        reps = readyLinkReps();
    }
    if (page == ready_face::Page::Ready && reps.voicePrompt == ready_reps::VoicePrompt::Speak &&
        !ready_voice::readyForSpokenStart(readyLinkVoiceContext().generation, millis())) {
        reps.voicePrompt = ready_reps::VoicePrompt::Pickup;
        reps.pickupBlocker = "Preparing microphone";
    }
    const bool canShowPostSet = reps.phase == ready_reps::Phase::Idle || reps.returningToDeck();
    // A reboot can reconcile an old set while the user is reading Settings.
    // Let the background stop complete there; an unconfirmed write still takes priority.
    const bool backgroundStop = reps.phase == ready_reps::Phase::Stopping && !reps.ended;
    if (!canShowPostSet && !backgroundStop) page = ready_face::Page::Ready;
    if (reps.phase==ready_reps::Phase::Idle || reps.phase!=lastReps.phase) inspectConnection=false;
    static uint32_t bluetoothDrawAt=0;
    const bool refreshBluetooth=page==ready_face::Page::Bluetooth &&
        (bluetoothPanel.dirty || millis()-bluetoothDrawAt>=150);
    if (refreshBluetooth) {
        bluetoothDrawAt=millis();
        if (bluetoothPanel.connected(readyLinkPairing())) closeBluetooth(true);
    }
    const uint32_t now = ready_link::nowMs();
    if (reps.stallStopped && !lastReps.stallStopped) {
        stallFlashVisible = true;
        stallFlashAt = now;
        ready_haptic::pulse(reviewPrefs.vibration);
    } else if (now - stallFlashAt >= 800) {
        stallFlashVisible = false;
    }
    // Ring the rest alert when it reaches zero, even when both pages expire
    // on that tick. An explicit dismissal never emits a rest-finished alert.
    if ((onPostSetPage() || overlayBehindBluetooth()) && lastRemaining && postSet.restRemaining(now) == 0)
        ready_haptic::pulse(reviewPrefs.vibration);
    if (reps.phase == ready_reps::Phase::Idle && pendingFirstLoadCheck) {
        pendingFirstLoadCheck = false;
        const bool saved = storageReady && settings.putBool("load-verified", true) == 1;
        saveFailed = !saved;
        if (saved) {
            modeView.firstLoadCheck = false;
            publishWorkoutSelection();
        }
    }
    // A real stop failure can interrupt an overlay. Resume its original timer on acknowledgment.
    const bool wasInterrupted = lastReps.phase == ready_reps::Phase::StopUnknown ||
                                lastReps.phase == ready_reps::Phase::Stopping;
    if (canShowPostSet && page == ready_face::Page::Ready && wasInterrupted && postSet.visible(now)) {
        readyLinkEnablePickup(false);
        showPostSetPage();
    }
    if (onPostSetPage() && !postSet.visible(now)) {
        closePostSet();
    } else if (reps.phase == ready_reps::Phase::Idle && page == ready_face::Page::Ready &&
               lastReps.phase == ready_reps::Phase::StopSent && !postSet.visible(now)) {
        readyLinkEnablePickup(true);
    }
    const unsigned remaining = (onPostSetPage() || overlayBehindBluetooth()) ? postSet.restRemaining(now) : 0;
    if (oldPage != page || reps.source != lastReps.source) dialResponse = {};
    if (reps.phase == ready_reps::Phase::Active) {
        const auto cues = setCues.update(reps.working, reps.review.targetCueSerial,
                                         reviewPrefs.repReminder, reviewPrefs.tutCue);
        if (cues.rep) { repCueVisible = true; repCueAt = now; }
        if (cues.target) { targetCueVisible = true; targetCueAt = now; }
        // RC33: the rim pulses with each confirmed working rep (Rep beats rules:
        // no warmups, one pulse for a batch).
        // RC34: draw the new number alone first; the ring flash follows on the
        // next pass so the rep frame stays as light as RC32's.
        if (repFlashPending) { repFlashPending = false; repFlashVisible = true; repFlashAt = now; }
        if (cues.workingAdvance) repFlashPending = true;
        // RC36 rep counter on the speaker: warm-ups beep, working reps beep or are spoken.
        if (reps.warmup > lastReps.warmup && reps.working == 0) ready_audio::warmupRep(reviewPrefs.repCounter);
        // RC37: count aloud at the top of the rep, when the grey number appears,
        // instead of when the trainer confirms it near the bottom. A confirmed
        // rep that never showed as pending is still announced then. If a pending
        // rep is dropped (not counted), the next top announces that number again,
        // the same way the screen shows it.
        static uint32_t announcedRep = 0;
        if (!reps.working && !reps.pendingRep) announcedRep = 0;
        if (!reps.pendingRep && reps.working < announcedRep) announcedRep = reps.working;
        const uint32_t heardRep = reps.pendingRep ? reps.working + 1 : reps.working;
        if (heardRep > announcedRep && (reps.pendingRep || cues.workingAdvance)) {
            announcedRep = heardRep;
            ready_audio::workingRep(reviewPrefs.repCounter, heardRep);
        }
        if (cues.rep || cues.target) {
            ready_haptic::pulse(reviewPrefs.vibration);
        } else if (cues.workingAdvance && reviewPrefs.repBeats && reviewPrefs.vibration) {
            const auto beat = ready_haptic::pulse(true, ready_haptic::alert750ms);
            if (beat != ready_haptic::Result::Sent && Serial)
                Serial.printf("Working rep %lu haptic: %s\r\n",
                              static_cast<unsigned long>(reps.working), ready_haptic::message(beat));
        }
        // RC34: velocity loss as Phoenix: one buzz the first time a rep is 20%
        // slower than the first full-weight rep; with Speed auto-end on, two such
        // reps in a row end the set with the normal stop.
        if (reps.insight.slowEvents && !speedBuzzed) {
            speedBuzzed = true;
            ready_haptic::pulse(reviewPrefs.vibration, ready_haptic::alert750ms);
            if (Serial) Serial.printf("Velocity loss %d%% at working rep %lu\r\n", int(reps.insight.lossPercent),
                                      static_cast<unsigned long>(reps.working));
        }
        // The stop itself is sent by the Bluetooth worker (readyLinkSetEndOptions).
        if (now - repCueAt >= kCueDurationMs) repCueVisible = false;
        if (repFlashVisible && now - repFlashAt >= kRepFlashMs) repFlashVisible = false;
        if (now - targetCueAt >= kCueDurationMs) targetCueVisible = false;
    } else {
        setCues = {};
        repCueVisible = targetCueVisible = false;
        repFlashVisible = repFlashPending = false;
        speedBuzzed = false;
    }
    const bool repsChanged = reps.phase != lastReps.phase || reps.armed != lastReps.armed ||
                             reps.needsDock != lastReps.needsDock ||
                             (page == ready_face::Page::Ready && reps.returningToDeck() && reps.deckStatus != lastReps.deckStatus) ||
                             reps.voicePrompt != lastReps.voicePrompt ||
                             reps.pickupPrompt != lastReps.pickupPrompt || reps.pickupBlocker != lastReps.pickupBlocker ||
                             reps.stallStopped != lastReps.stallStopped ||
                             reps.bootStopPending != lastReps.bootStopPending ||
                             reps.source != lastReps.source || reps.status != lastReps.status ||
                             reps.warmup != lastReps.warmup || reps.working != lastReps.working ||
                             reps.pendingRep != lastReps.pendingRep || reps.weakSignal != lastReps.weakSignal ||
                             reps.warmupTarget != lastReps.warmupTarget || reps.setupSeconds != lastReps.setupSeconds ||
                             reps.insight != lastReps.insight;
    if (panelReady && (oldPage != page || oldMenuDraft != menu.draft)) {
        const bool preview = page == ready_face::Page::SettingEditor && menu.focus == ready_menu::Item::Brightness;
        ready_panel::setBrightness(preview ? menu.draft : reviewPrefs.brightness);
        // Leaving the editor by Back, a swipe or a starting set restores the saved rotation.
        const bool turning = page == ready_face::Page::SettingEditor && menu.focus == ready_menu::Item::Rotation;
        setScreenRotation(turning ? menu.draft : reviewPrefs.rotation);
    }
    if (page == ready_face::Page::CustomColor && customEditor.step == custom_color::Step::Preview &&
        millis() - customPlayAt >= custom_color::playMs) {
        customEditor.playing = (customEditor.playing + 1) % custom_color::slots;
        customPlayAt = millis();
    }
    const ReadyLedStatus ledStatus = readyLinkLedStatus();
    updateClockPress(touching && !wakeContact && contactPage==page && isClockPage() &&
                     clockAtContact==displayedClockState());
    const bool clockFrame = clockNeedsPaint(millis());
    static uint32_t updateDrawAt = 0;  // RC36: speaker status on the Speaker page.
    const bool updateTick = page == ready_face::Page::Speaker && millis() - updateDrawAt >= 400;
    if (updateTick) updateDrawAt = millis();
    static uint32_t diagnosticsDrawAt = 0;  // RC35: refresh temperatures.
    const bool diagnosticsTick = page == ready_face::Page::MachineDiagnostics && millis() - diagnosticsDrawAt >= 2000;
    if (diagnosticsTick) diagnosticsDrawAt = millis();
    const bool newFault = updateTick || diagnosticsTick || (page == ready_face::Page::MachineDiagnostics &&
                          displayedFaultRevision != ready_link::faultRevision.load());
    const bool changed = newFault || status != lastStatus || oldTarget != targetLb || oldPage != page ||
                         !(oldCustom == customEditor) || oldPreview != previewScheme || lastLedStatus != ledStatus ||
                         oldCountdown != modeView.countdownSeconds || wasCountdownEnabled != modeView.countdownEnabled ||
                         oldFirstCheck != modeView.firstLoadCheck ||
                         oldQuickSteps != quickSteps || oldComplications != modeView.showComplications ||
                         repsChanged || oldSaveFailed != saveFailed ||
                         oldModes != modeView.packed() || oldOptions != modeView.optionsPacked() ||
                         oldModeCursor != modeView.cursor || oldDraft != modeView.draft ||
                         oldMenuItem != menu.focus || oldMenuDraft != menu.draft ||
                         oldClockCursor != menu.clockCursor || oldClockMask != reviewPrefs.clockMask ||
                         oldTimerFavorites != reviewPrefs.timerPresets ||
                         oldMenuToggle != menu.draftOn || previousHapticStatus != hapticTestStatus ||
                         previousVoiceTest != voiceTestResult || wasMicrophoneReady != microphoneReady ||
                         lastRemaining != remaining ||
                         oldRepCue != repCueVisible || oldTargetCue != targetCueVisible ||
                         oldRepFlash != repFlashVisible || restPulseChanged ||
                         wasFlashingStall != stallFlashVisible ||
                         oldModeSaveFailed != modeSaveFailed;
    // Only a quiet Home screen can sleep. Keep the BLE worker, pickup gate,
    // voice recognizer and stop/recovery flow running with the screen dark.
    const bool idleHome = page == ready_face::Page::Ready && reps.phase == ready_reps::Phase::Idle &&
                          reps.source == ready_reps::Source::Idle && !reps.bootStopPending &&
                          reps.voicePrompt != ready_reps::VoicePrompt::Speak &&
                          reps.pickupPrompt != ready_reps::PickupPrompt::Settle;
    const bool connectionChanged = (status == ReadyLinkStatus::Connected) != (lastStatus == ReadyLinkStatus::Connected);
    const bool newAlert = (reps.voicePrompt == ready_reps::VoicePrompt::Unavailable && reps.voicePrompt != lastReps.voicePrompt) ||
                          (ledStatus == ReadyLedStatus::Failed && ledStatus != lastLedStatus) ||
                          (saveFailed && !oldSaveFailed) || (modeSaveFailed && !oldModeSaveFailed);
    const uint32_t screenNow = millis();
    if (!idleHome || turned || touching || gesture || connectionChanged || newAlert ||
        oldPage != page || reps.phase != lastReps.phase || reps.bootStopPending != lastReps.bootStopPending)
        screenIdle.activity(screenNow);
    const bool shouldSleep = idleHome && screenIdle.expired(screenNow, reviewPrefs.sleepSeconds);
    const bool timeClockInput = traceClockInput && (turned || gesture || tracePress) &&
        (ready_face::clockPage(oldPage) || isClockPage()) && !wasAsleep;
    const uint32_t drawStartedUs = timeClockInput ? micros() : 0;
    if (panelReady && shouldSleep && !wasAsleep) ready_panel::setSleeping(true);
    if (panelReady && wasAsleep && !shouldSleep) {
        ready_face::begin(ready_panel::display());
        drawReady(status, ledStatus, reps);
        ready_panel::setSleeping(false);
    } else if (!ready_panel::sleeping &&
               (clockFrame || refreshBluetooth || wasInspecting != inspectConnection || changed || reps.load != lastReps.load ||
                lastBattery != batteryLevel)) {
        const uint32_t frameStartUs = micros();
        drawReady(status, ledStatus, reps);
        const bool counting = reps.source != ready_reps::Source::Idle && !reps.returningToDeck();
        const int screen = page == ready_face::Page::Ready ? (counting ? ready_perf::HomeSet : ready_perf::Home) :
                           page == ready_face::Page::Stopwatch ? ready_perf::Stopwatch :
                           page == ready_face::Page::Timer ? ready_perf::Timer : ready_perf::Other;
        ready_perf::noteFrame(screen, micros() - frameStartUs, repSeqBeforeSnapshot, ready_link::nowMs());
    }
    if (Serial) {
        if (timeClockInput) {
            // Capture before writing to USB. This measures this input loop and
            // synchronous display work, excluding earlier time under the finger.
            const uint32_t finishedUs = micros();
            const char* event = gesture ? (input.kind == touch_retry::Kind::Tap ? "tap" :
                                            input.kind == touch_retry::Kind::Hold ? "hold" : "swipe") :
                                            (turned ? "turn" : "press");
            const char* screen = page == ready_face::Page::Timer ? "Timer" :
                                 page == ready_face::Page::Stopwatch ? "Stopwatch" : "Home/other";
            Serial.printf("Clock input | %s -> %s | before-draw-us=%lu | draw-us=%lu", event, screen,
                          static_cast<unsigned long>(drawStartedUs - loopStartedUs),
                          static_cast<unsigned long>(finishedUs - drawStartedUs));
            if (turned) Serial.printf(" | first-detent-to-done-us=%lu", static_cast<unsigned long>(finishedUs - firstDetentUs));
            Serial.println();
        }
        serviceSetTrace(!consoleOpen);
        static const char* previousReadiness = nullptr;
        const char* readiness = readyLinkReadiness();
        if (!consoleOpen || previousReadiness != readiness) {
            Serial.printf("Workout readiness: %s\r\n", readiness);
            previousReadiness = readiness;
        }
        if (!consoleOpen) {
            Serial.printf("Ready dial %s | panel %s | encoder %s | saved settings %s\r\n",
                          ready_bluetooth_ui::firmware, panelReady ? "initialized" : "failed", encoderReady ? "initialized" : "failed",
                          storageReady ? "available" : "unavailable");
        }
        if (!consoleOpen || changed) {
            Serial.printf("Trainer: %s | Mode: %s", linkText(status), modeView.selectedName());
            if (modeView.selected == ready_modes::kEcho)
                Serial.printf(" | Echo level: %s\r\n", ready_modes::kEchoLevels[modeView.echoLevel]);
            else {
                char target[16];
                ready_weight::formatTarget(target, sizeof(target), targetLb, reviewPrefs.metric);
                Serial.printf(" | Target: %s %s/cable\r\n", target, ready_weight::unit(reviewPrefs.metric));
            }
            if (reps.source != ready_reps::Source::Idle)
                Serial.printf("%s count | Warmup %lu/%lu | Working %lu\r\n",
                              reps.source == ready_reps::Source::Trainer ? "Trainer" : "Unloaded",
                              static_cast<unsigned long>(reps.warmup), static_cast<unsigned long>(reps.warmupTarget),
                              static_cast<unsigned long>(reps.working));
        }
        if (Serial.available()) {
            const int key = Serial.read();
            if (key == 'V') Serial.printf("IMP-DIAL-BENCH RC%d/1\r\n", ready_bluetooth_ui::benchBuild);
            if (key == 'A' || key == 'B')
                Serial.println(readyLinkBenchStart(key == 'A' ? 1 : 2) ? "IMP-DIAL-BENCH OK" : "IMP-DIAL-BENCH WAIT");
            if (key == 'S') {
                Serial.println("IMP-DIAL-BENCH BEGIN");
                readyLinkPrintBench(Serial);
                Serial.println("IMP-DIAL-BENCH END");
            }
            if (key == 'X') {
                readyLinkBenchEnd();
                Serial.println("IMP-DIAL-BENCH CLOSED");
            }
            if (key == '?') {
                Serial.println("IMP-DIAL-REPORT BEGIN");
                readyLinkPrintLastSetReport(Serial);
                Serial.println("IMP-DIAL-REPORT END");
            }
            if (key == 'r') readyLinkRetry();
            if (key == 'T') {
                ready_perf::setLiveLog(!ready_perf::liveLog, ready_link::nowMs());
                Serial.println(ready_perf::liveLog ? "IMP-DIAL-SPEED ON" : "IMP-DIAL-SPEED OFF");
            }
            if (key == 'p') {
                traceClockInput = !traceClockInput;
                Serial.println(traceClockInput ? "Clock input timing on" : "Clock input timing off");
            }
        }
        // RC32: each speed block is followed by the live forces check.
        if (ready_perf::serviceLiveLog(Serial, ready_link::nowMs())) readyLinkPrintLiveCheck(Serial);
        consoleOpen = true;
    } else {
        if (ready_perf::liveLog) ready_perf::setLiveLog(false, ready_link::nowMs());
        traceClockInput = false;
        if (consoleOpen) readyLinkEnableUsbTrace(false);
        consoleOpen = false;
    }
    lastStatus = status;
    lastLedStatus = ledStatus;
    lastReps = reps;
    lastRemaining = remaining;
    delay(shouldSleep && ready_panel::sleeping ? 15 : 2);
}
