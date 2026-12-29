#pragma once

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include "ready_bluetooth_ui.hpp"
#include "ready_modes.hpp"
#include "ready_rotation.hpp"
#include "ready_workout.hpp"

namespace ready_menu {

constexpr int durationStep = 15;
constexpr int maxSeconds = 600;
constexpr int maxReminder = 99;
constexpr int timerBit = 1;
constexpr int stopwatchBit = 2;
constexpr int allClocks = timerBit | stopwatchBit;

struct SleepChoice {
    int seconds;
    const char* label;
};
constexpr SleepChoice sleepChoices[] = {{0, "Off"}, {30, "30 s"}, {60, "1 min"}, {120, "2 min"}, {300, "5 min"}};
constexpr int sleepChoiceCount = sizeof(sleepChoices) / sizeof(sleepChoices[0]);
constexpr int defaultSleepIndex = 2;

inline int sleepIndex(int seconds) {
    for (int i = 0; i < sleepChoiceCount; ++i)
        if (seconds == sleepChoices[i].seconds) return i;
    return defaultSleepIndex;
}

inline int limit(int value, int low, int high) {
    return value < low ? low : (value > high ? high : value);
}

inline void formatTime(char* out, std::size_t size, int seconds) {
    std::snprintf(out, size, "%d:%02d", seconds / 60, seconds % 60);
}

struct Prefs {
    bool metric = false;
    int brightness = 100;
    int sleepSeconds = sleepChoices[defaultSleepIndex].seconds;
    bool summaryOn = true;
    bool restOn = false;      // RC34: retired; kept for the saved format.
    bool tutCue = true;
    bool vibration = true;
    bool repBeats = true;
    bool voiceStart = false;
    bool voiceStop = false;
    bool clockVoice = false;
    int clockMask = allClocks;
    bool timerPresets = true;
    bool weightGauge = true;
    int stallSeconds = 0;
    int summarySeconds = 90;  // RC34: also the rest countdown (RC33 rest default).
    int restSeconds = 90;
    int repReminder = 0;
    bool speedAutoEnd = true;
    int stopAtTop = 0;
    int repCounter = 0;        // RC36: speaker rep counter. 0 Off, 1 Beeps, 2 Male voice, 3 Female voice.
    int speakerVolume = 60;    // RC36: percent, set on the Speaker page.
    bool landing = true;       // RC37: landing animation at power-on.
    bool fiendish = false;     // RC37: Fiendish Theme mode names (display only).
    bool speakerOn = true;     // RC37: speaker chip Bluetooth; Off stops searching, keeps the pairing.         // RC34: rep target; the stop goes at the top of that rep. 0 = Off.  // RC34: end the set after two reps at 20 percent velocity loss.

    bool anyVoice() const { return voiceStart || voiceStop || (clockVoice && clockMask); }

    // Store the toggles and their remembered durations together in one NVS write.
    // Existing mode, LED, weight and countdown settings retain their original keys.
    static constexpr int previousFormat = 1 << 23;
    static constexpr int format = 1 << 24;
    int packed() const {
        return format | (summarySeconds / durationStep) | ((restSeconds / durationStep) << 6)
               | (repReminder << 12) | (int(summaryOn) << 19)
               | (int(restOn) << 20) | (int(tutCue) << 21) | (int(vibration) << 22)
               | (int(stallSeconds > 0) << 23) | (int(metric) << 25)
               | (((100 - brightness) / 10) << 26);
    }

    void restore(int stored) {
        const int summary = (stored & 63) * durationStep;
        const int rest = ((stored >> 6) & 63) * durationStep;
        const int reminder = (stored >> 12) & 127;
        // The previous marker now holds the opt-in bit in the new format.
        // All previously saved time, reminder and vibration fields stay put.
        const int originalFields = stored & ((1 << 25) - 1);
        const int dimSteps = static_cast<unsigned>(stored) >> 26;
        if (originalFields < previousFormat || dimSteps > 9 ||
            summary < durationStep || summary > maxSeconds ||
            rest < durationStep || rest > maxSeconds || reminder > maxReminder) {
            *this = Prefs{};
            return;
        }
        brightness = 100 - 10 * dimSteps;
        metric = (stored & (1 << 25)) != 0;
        summaryOn = (stored & (1 << 19)) != 0;
        restOn = (stored & (1 << 20)) != 0;
        tutCue = (stored & (1 << 21)) != 0;
        vibration = (stored & (1 << 22)) != 0;
        stallSeconds = originalFields >= format && (stored & (1 << 23)) ? ready_workout::phoenixStallSeconds : 0;
        summarySeconds = summary;
        restSeconds = rest;
        repReminder = reminder;
        // RC34: Rest timer is gone; the summary page holds the rest. Carry a
        // longer saved rest into the summary so the page lasts as it did in RC33.
        if (restOn && restSeconds > summarySeconds) summarySeconds = restSeconds;
        summaryOn = summaryOn || restOn;
        restOn = false;  // Saved as off from now on; only Set summary decides.
    }

    int rotation = 0;          // Clockwise steps of 15 degrees.

    template<class Storage>
    void load(Storage& storage) {
        restore(storage.getInt("review-options", 0));
        const int storedSleep = storage.getInt("screen-sleep", sleepChoices[defaultSleepIndex].seconds);
        sleepSeconds = sleepChoices[sleepIndex(storedSleep)].seconds;
        const int seconds = storage.getInt("stall-delay", stallSeconds);
        if (seconds >= 0 && seconds <= ready_workout::maxStallSeconds) stallSeconds = seconds;
        repBeats = storage.getBool("rep-beats", true);
        const bool priorSetVoice = storage.getBool("voice-control", false);
        voiceStart = storage.getBool("voice-start", priorSetVoice);
        voiceStop = storage.getBool("voice-stop", priorSetVoice);
        clockVoice = storage.getBool("clock-voice", false);
        const int oldClocks = storage.getBool("clock-pages", true) ? allClocks : 0;
        const int visibleClocks = storage.getInt("clock-mask", oldClocks);
        clockMask = visibleClocks >= 0 && visibleClocks <= allClocks ? visibleClocks : oldClocks;
        timerPresets = storage.getBool("timer-presets", true);
        weightGauge = storage.getBool("weight-gauge", true);
        speedAutoEnd = storage.getBool("speed-auto-end", true);
        const int top = storage.getInt("stop-at-top", 0);
        stopAtTop = top >= 0 && top <= maxReminder ? top : 0;
        // RC36: Speaker cues (RC35) becomes the rep counter; a saved On means Beeps.
        const int counter = storage.getInt("rep-counter", storage.getBool("speaker-cues", false) ? 1 : 0);
        repCounter = counter >= 0 && counter <= 3 ? counter : 0;
        const int volume = storage.getInt("speaker-volume", 60);
        speakerVolume = volume >= 0 && volume <= 100 ? volume : 60;
        landing = storage.getBool("landing", true);
        fiendish = storage.getBool("fiendish", false);
        speakerOn = storage.getBool("speaker-on", true);
        // V1.1 saved quarter turns under "rotation"; that value is left alone so
        // going back to V1.1 still works.
        const int quarters = storage.getInt("rotation", 0);
        const int oldStep = quarters >= 0 && quarters <= 3 ? quarters * ready_rotation::stepsPerQuarter : 0;
        rotation = ready_rotation::valid(storage.getInt("rotation-15", oldStep));
    }

    template<class Storage>
    bool save(Storage& storage) const {
        return storage.putInt("review-options", packed()) == sizeof(int32_t);
    }
};

enum class Item { Bluetooth, Brightness, FirmwareVersion, LedColor, MachineDiagnostics, RepBeats, RepReminder,
                  SpeedEnd, ScreenSleep, Summary, Complications, Stall, Countdown, TrainingModes, TutCue, Vibration,
                  VoiceControl, VoiceStart, VoiceStop, ClockVoice, ClockPages,
                  WeightGauge, WeightTurning, Units, StopAtTop, RepCounter, Speaker,
                  Landing, SpeakerPower, FiendishTheme,  // RC37 / V1
                  Rotation,
                  Count };

enum class Group { Training, Settings };

// Each list wraps independently. Keep the items alphabetical by their displayed labels.
constexpr Item trainingItems[] = {
    Item::RepBeats, Item::RepCounter, Item::RepReminder, Item::Summary, Item::SpeedEnd,
    Item::Stall, Item::Countdown, Item::StopAtTop, Item::ClockPages, Item::TrainingModes, Item::Complications, Item::TutCue, Item::VoiceControl
};
constexpr Item settingsItems[] = {
    Item::Bluetooth, Item::Brightness, Item::FiendishTheme, Item::FirmwareVersion, Item::Landing, Item::LedColor, Item::MachineDiagnostics,
    Item::Rotation, Item::ScreenSleep, Item::Speaker, Item::SpeakerPower, Item::Vibration, Item::WeightGauge, Item::WeightTurning, Item::Units
};
constexpr Item voiceItems[] = { Item::ClockVoice, Item::VoiceStart, Item::VoiceStop };
constexpr int voiceCount = sizeof(voiceItems) / sizeof(voiceItems[0]);
constexpr int trainingCount = sizeof(trainingItems) / sizeof(trainingItems[0]);
constexpr int settingsCount = sizeof(settingsItems) / sizeof(settingsItems[0]);
static_assert(trainingCount + settingsCount + voiceCount == static_cast<int>(Item::Count), "Every setting needs a menu page");

inline const char* label(Item item) {
    switch (item) {
        case Item::Bluetooth: return "Bluetooth";
        case Item::Brightness: return "Brightness";
        case Item::FirmwareVersion: return "Firmware version";
        case Item::LedColor: return "LED color";
        case Item::MachineDiagnostics: return "Machine diagnostics";
        case Item::RepBeats: return "Rep beats";
        case Item::RepReminder: return "Rep reminder";
        case Item::SpeedEnd: return "Speed auto-end";
        case Item::StopAtTop: return "Stop at top";
        case Item::RepCounter: return "Rep counter";
        case Item::Speaker: return "Speaker";
        case Item::Rotation: return "Screen rotation";
        case Item::ScreenSleep: return "Screen sleep";
        case Item::Summary: return "Set summary";
        case Item::Complications: return "Mode shortcut";
        case Item::Stall: return "Stall stop";
        case Item::Countdown: return "Start countdown";
        case Item::TrainingModes: return "Training modes";
        case Item::TutCue: return "TUT target cue";
        case Item::Vibration: return "Vibration";
        case Item::VoiceControl: return "Voice control";
        case Item::ClockVoice: return "Clock voice";
        case Item::VoiceStart: return "Voice start";
        case Item::VoiceStop: return "Voice stop";
        case Item::ClockPages: return "Timer & stopwatch";
        case Item::WeightGauge: return "Weight ticks";
        case Item::WeightTurning: return "Weight turning";
        case Item::Units: return "Weight units";
        case Item::Landing: return "Landing screen";
        case Item::FiendishTheme: return "Fiendish Theme";
        case Item::SpeakerPower: return "Speaker Bluetooth";
        default: return "";
    }
}

inline const char* toggleText(bool on) { return on ? "On" : "Off"; }
inline const char* repCounterText(int mode) {
    static const char* names[] = {"Off", "Beeps", "Male voice", "Female voice"};
    return names[mode >= 0 && mode <= 3 ? mode : 0];
}

inline void value(char* out, std::size_t size, Item item, const Prefs& prefs,
                  const ready_modes::View& modes, bool quickSteps, const char* ledName) {
    const char* text = "";
    switch (item) {
        case Item::Summary:
            // RC34: one dial. The summary page also counts down the rest.
            if (prefs.summaryOn) {
                formatTime(out, size, prefs.summarySeconds);
                return;
            }
            text = "Off";
            break;
        case Item::SpeedEnd: text = toggleText(prefs.speedAutoEnd); break;
        case Item::RepCounter: text = repCounterText(prefs.repCounter); break;
        case Item::Speaker: text = "Open"; break;
        case Item::StopAtTop:
            if (prefs.stopAtTop > 0) {
                std::snprintf(out, size, "Rep %d", prefs.stopAtTop);
                return;
            }
            text = "Off";
            break;
        case Item::RepReminder: {
            const int reps = prefs.repReminder;
            if (reps > 0) {
                std::snprintf(out, size, "%d %s", reps, reps == 1 ? "rep" : "reps");
                return;
            }
            text = "Off";
            break;
        }
        case Item::TutCue: text = toggleText(prefs.tutCue); break;
        case Item::Vibration: text = toggleText(prefs.vibration); break;
        case Item::RepBeats: text = toggleText(prefs.repBeats); break;
        case Item::VoiceControl:
        case Item::MachineDiagnostics: text = "Open"; break;
        case Item::ClockVoice: text = toggleText(prefs.clockVoice); break;
        case Item::VoiceStart: text = toggleText(prefs.voiceStart); break;
        case Item::VoiceStop: text = toggleText(prefs.voiceStop); break;
        case Item::ClockPages: {
            const int shown = int(bool(prefs.clockMask & timerBit)) + int(bool(prefs.clockMask & stopwatchBit));
            std::snprintf(out, size, "%d of 2", shown);
            return;
        }
        case Item::WeightGauge: text = toggleText(prefs.weightGauge); break;
        case Item::Landing: text = toggleText(prefs.landing); break;
        case Item::FiendishTheme: text = toggleText(prefs.fiendish); break;
        case Item::SpeakerPower: text = toggleText(prefs.speakerOn); break;
        case Item::Stall:
            if (prefs.stallSeconds > 0) {
                std::snprintf(out, size, "%d s", prefs.stallSeconds);
                return;
            }
            text = "Default";
            break;
        case Item::LedColor: text = ledName ? ledName : "Choose"; break;
        case Item::WeightTurning: text = quickSteps ? "Quick" : "Default"; break;
        case Item::TrainingModes: {
            int visible = 0;
            for (int id = 0; id < ready_modes::kCount; ++id)
                if (modes.mask & (1 << id)) ++visible;
            std::snprintf(out, size, "%d of %d", visible, ready_modes::kCount);
            return;
        }
        case Item::Countdown:
            if (modes.countdownEnabled) {
                std::snprintf(out, size, "%d s", modes.countdownSeconds);
                return;
            }
            text = "Off";
            break;
        case Item::Complications: text = toggleText(modes.showComplications); break;
        case Item::Units: text = prefs.metric ? "kg" : "lb"; break;
        case Item::Rotation:
            if (prefs.rotation) {
                std::snprintf(out, size, "%d deg", ready_rotation::degrees(prefs.rotation));
                return;
            }
            text = "Normal";
            break;
        case Item::ScreenSleep: text = sleepChoices[sleepIndex(prefs.sleepSeconds)].label; break;
        case Item::Brightness: std::snprintf(out, size, "%d%%", prefs.brightness); return;
        case Item::FirmwareVersion: text = ready_bluetooth_ui::firmware; break;
        case Item::Bluetooth: text = "Open"; break;
        default: break;
    }
    std::snprintf(out, size, "%s", text);
}

struct Menu {
    Group group = Group::Settings;
    Item focus = settingsItems[0];
    Item inactiveFocus = trainingItems[0];
    int clockCursor = 0;
    int draft = 0;
    bool draftOn = false;

    void selectGroup(Group selected) {
        if (selected == group) return;
        const Item previous = focus;
        focus = inactiveFocus;
        inactiveFocus = previous;
        group = selected;
    }

    Item neighbor(int offset) const {
        const bool training = group == Group::Training;
        const bool voice = isVoiceSwitch();
        const Item* items = voice ? voiceItems : (training ? trainingItems : settingsItems);
        const int count = voice ? voiceCount : (training ? trainingCount : settingsCount);
        int index = 0;
        while (index < count && items[index] != focus) ++index;
        return items[(index + count + offset % count) % count];
    }
    void move(int direction) { focus = neighbor(direction); }
    bool isDuration() const { return focus == Item::Summary; }
    bool isVoiceSwitch() const {
        return focus == Item::VoiceStart || focus == Item::VoiceStop || focus == Item::ClockVoice;
    }
    bool isClockSwitch() const { return false; }  // RC35: Timer favorites moved to the clock pages editor.
    bool hasSwitch() const {
        // RC34: Set summary and Start countdown are single dials with Off at the start.
        return focus == Item::WeightGauge || focus == Item::Landing ||
               focus == Item::SpeakerPower || focus == Item::FiendishTheme ||
               isVoiceSwitch() || isClockSwitch();
    }
    bool isToggle() const {
        return isVoiceSwitch() || isClockSwitch() || focus == Item::WeightGauge || focus == Item::TutCue ||
               focus == Item::Landing || focus == Item::SpeakerPower ||
               focus == Item::FiendishTheme || focus == Item::Vibration || focus == Item::RepBeats || focus == Item::SpeedEnd;
    }

    // Write only the selected preference. The UI commits the in-memory copy
    // after the write so a failed save leaves its previous behavior intact.
    template<class Storage>
    bool saveVoiceOrClockSwitch(Storage& storage, const Prefs& p) const {
        switch (focus) {
            case Item::VoiceStart: return storage.putBool("voice-start", p.voiceStart);
            case Item::VoiceStop: return storage.putBool("voice-stop", p.voiceStop);
            case Item::ClockVoice: return storage.putBool("clock-voice", p.clockVoice);
            default: return false;
        }
    }

    bool hasHapticPreview() const { return focus == Item::Vibration || focus == Item::RepBeats; }

    void begin(const Prefs& prefs, int countdownSeconds = ready_workout::defaultCountdownSeconds,
               bool countdownEnabled = true) {
        switch (focus) {
            case Item::Summary: draft = prefs.summaryOn ? prefs.summarySeconds : 0; break;
            case Item::SpeedEnd: draftOn = prefs.speedAutoEnd; break;
            case Item::RepCounter: draft = prefs.repCounter; break;
            case Item::StopAtTop: draft = prefs.stopAtTop; break;
            case Item::Rotation: draft = prefs.rotation; break;
            case Item::ScreenSleep: draft = sleepIndex(prefs.sleepSeconds); break;
            case Item::RepReminder: draft = prefs.repReminder; break;
            case Item::TutCue: draftOn = prefs.tutCue; break;
            case Item::Vibration: draftOn = prefs.vibration; break;
            case Item::RepBeats: draftOn = prefs.repBeats; break;
            case Item::VoiceStart: draftOn = prefs.voiceStart; break;
            case Item::VoiceStop: draftOn = prefs.voiceStop; break;
            case Item::ClockVoice: draftOn = prefs.clockVoice; break;
            case Item::WeightGauge: draftOn = prefs.weightGauge; break;
            case Item::Landing: draftOn = prefs.landing; break;
            case Item::FiendishTheme: draftOn = prefs.fiendish; break;
            case Item::SpeakerPower: draftOn = prefs.speakerOn; break;
            case Item::Stall: draft = prefs.stallSeconds; break;
            case Item::Units: draftOn = prefs.metric; break;
            case Item::Brightness: draft = prefs.brightness; break;
            case Item::Countdown: draft = countdownEnabled ? countdownSeconds : 0; break;
            default: break;
        }
    }
    void turn(int direction) {
        if (isDuration()) draft = limit(draft + direction * durationStep, 0, maxSeconds);
        else if (focus == Item::Rotation) draft = ready_rotation::wrap(draft + direction);
        else if (focus == Item::ScreenSleep) draft = limit(draft + direction, 0, sleepChoiceCount - 1);
        else if (focus == Item::RepReminder || focus == Item::StopAtTop) draft = limit(draft + direction, 0, maxReminder);
        else if (focus == Item::Brightness) draft = limit(draft + direction * 10, 10, 100);
        else if (focus == Item::RepCounter) draft = limit(draft + direction, 0, 3);
        else if (focus == Item::Stall) draft = limit(draft + direction, 0, ready_workout::maxStallSeconds);
        else if (focus == Item::Countdown)
            draft = limit(draft + direction, 0, ready_workout::maxCountdownSeconds);
        else if ((isToggle() || focus == Item::Units) && direction != 0) draftOn = direction > 0;
    }
    void toggle() { if (hasSwitch() || isToggle()) draftOn = !draftOn; }
    void apply(Prefs& prefs) const {
        switch (focus) {
            case Item::Summary:
                prefs.summaryOn = draft > 0;
                if (draft > 0) prefs.summarySeconds = draft;  // Off keeps the last duration.
                break;
            case Item::SpeedEnd: prefs.speedAutoEnd = draftOn; break;
            case Item::RepCounter: prefs.repCounter = draft; break;
            case Item::StopAtTop: prefs.stopAtTop = draft; break;
            case Item::Rotation: prefs.rotation = draft; break;
            case Item::ScreenSleep: prefs.sleepSeconds = sleepChoices[draft].seconds; break;
            case Item::RepReminder: prefs.repReminder = draft; break;
            case Item::TutCue: prefs.tutCue = draftOn; break;
            case Item::Vibration: prefs.vibration = draftOn; break;
            case Item::RepBeats: prefs.repBeats = draftOn; break;
            case Item::VoiceStart: prefs.voiceStart = draftOn; break;
            case Item::VoiceStop: prefs.voiceStop = draftOn; break;
            case Item::ClockVoice: prefs.clockVoice = draftOn; break;
            case Item::WeightGauge: prefs.weightGauge = draftOn; break;
            case Item::Landing: prefs.landing = draftOn; break;
            case Item::FiendishTheme: prefs.fiendish = draftOn; break;
            case Item::SpeakerPower: prefs.speakerOn = draftOn; break;
            case Item::Stall: prefs.stallSeconds = draft; break;
            case Item::Units: prefs.metric = draftOn; break;
            case Item::Brightness: prefs.brightness = draft; break;
            default: break;
        }
    }
    void draftValue(char* out, std::size_t size) const {
        if (isDuration() && draft == 0) std::snprintf(out, size, "Off");
        else if (isDuration()) formatTime(out, size, draft);
        else if (focus == Item::Rotation) std::snprintf(out, size, "%d", ready_rotation::degrees(draft));
        else if (focus == Item::ScreenSleep) std::snprintf(out, size, "%s", sleepChoices[draft].label);
        else if (focus == Item::Countdown && draft == 0) std::snprintf(out, size, "Off");
        else if (focus == Item::Countdown) std::snprintf(out, size, "%d", draft);
        else if (focus == Item::Brightness) std::snprintf(out, size, "%d%%", draft);
        else if (focus == Item::RepCounter) std::snprintf(out, size, "%s", repCounterText(draft));
        else if (focus == Item::Units) std::snprintf(out, size, "%s", draftOn ? "kg" : "lb");
        else if (focus == Item::Stall && draft == 0) std::snprintf(out, size, "Default");
        else if (focus == Item::Stall) std::snprintf(out, size, "%d", draft);
        else if ((focus == Item::RepReminder || focus == Item::StopAtTop) && draft > 0) std::snprintf(out, size, "%d", draft);
        else std::snprintf(out, size, "%s", focus == Item::RepReminder || focus == Item::StopAtTop ? "Off" : toggleText(draftOn));
    }
};

} // namespace ready_menu
