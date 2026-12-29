#pragma once

#include "ready_weight.hpp"

namespace ready_modes {
// IDs are persisted. New modes can appear anywhere in the picker.
// RC37: names shown everywhere come from name(). With the Fiendish Theme switch on they
// come from kFiendishNames instead. IDs, picker slots, visibility bits, per-rep slots,
// saved encodings and trainer profiles never depend on the displayed name.
constexpr const char* kNames[] = {"Old School", "TUT", "Echo", "Pump", "Eccentric Only", "TUT Beast Mode"};
constexpr const char* kFiendishNames[] = {"Ironforged", "Chainbound", "Retribution", "Fury", "Descent", "Balor Mode"};
static_assert(sizeof(kNames) == sizeof(kFiendishNames), "Every mode needs a Fiendish Theme name");
constexpr const char* kEchoLevels[] = {"Hard", "Harder", "Hardest", "Epic"};
constexpr int kOldSchool = 0, kTut = 1, kEcho = 2, kPump = 3, kEccentricOnly = 4, kTutBeast = 5;
constexpr int kPickerOrder[] = {kOldSchool, kTut, kTutBeast, kEcho, kPump, kEccentricOnly};
constexpr int kCount = sizeof(kNames) / sizeof(kNames[0]);

inline bool& fiendishTheme() { static bool on = false; return on; }
inline void setFiendishTheme(bool on) { fiendishTheme() = on; }
inline const char* name(int id) {
    if (id < 0 || id >= kCount) return "?";
    return fiendishTheme() ? kFiendishNames[id] : kNames[id];
}
constexpr int kLevelCount = sizeof(kEchoLevels) / sizeof(kEchoLevels[0]);
constexpr int kAll = (1 << kCount) - 1;
constexpr int kDefaultMask = (1 << kOldSchool) | (1 << kTut) | (1 << kTutBeast) | (1 << kEcho);
constexpr int kModeFormat = 1 << 11;     // Older values used eleven bits.
constexpr int kOptionsFormat = 1 << 17;  // Original options used fourteen bits.

enum class LoadSetup { Ready, Unsupported, FirstOldSchool, TestWeight, TestWeightPerRep, EchoOptions, BelowMinimum, PerRepOff, InvalidProgression, InvalidEchoOptions };

constexpr int kMaxTargetLb = ready_weight::maxLb;

inline const char* firstOldSchoolHint(bool metric) {
    return metric ? "First check: 1 to 4.5 kg · Per rep Off" : "First check: 2.2 to 10 lb · Per rep Off";
}

inline const char* minimumWeightHint(bool metric) {
    return metric ? "Minimum 1 kg per cable" : "Minimum 2.2 lb per cable";
}

constexpr bool validProgression(int stepKg) { return stepKg >= -3 && stepKg <= 3; }

constexpr bool validEchoOptions(int level, int eccentricPercent) {
    return level >= 0 && level < kLevelCount && eccentricPercent >= 100 &&
           eccentricPercent <= 130 && eccentricPercent % 10 == 0;
}

inline LoadSetup checkLoadSetup(int mode, double pounds, int progressionKg, int echoLevel,
                                int eccentricPercent, bool firstOldSchool) {
    const bool baseline = pounds == 10 || pounds == 4.5 / ready_weight::kgPerLb;
    switch (mode) {
        case kOldSchool:
            if (firstOldSchool && (pounds < ready_weight::minLb || pounds > 10 || progressionKg != 0)) return LoadSetup::FirstOldSchool;
            break;
        case kTut:
        case kTutBeast:
        case kPump:
            if (firstOldSchool && (!baseline || progressionKg != 0)) return LoadSetup::TestWeightPerRep;
            break;
        case kEccentricOnly:
            if (firstOldSchool && (!baseline || progressionKg != 0)) return LoadSetup::TestWeight;
            if (progressionKg != 0) return LoadSetup::PerRepOff;
            break;
        case kEcho:
            if (firstOldSchool && (echoLevel < 0 || echoLevel > 1 || eccentricPercent != 100 || progressionKg != 0))
                return LoadSetup::EchoOptions;
            return validEchoOptions(echoLevel, eccentricPercent) && progressionKg == 0
                ? LoadSetup::Ready : LoadSetup::InvalidEchoOptions;
        default:
            return LoadSetup::Unsupported;
    }
    if (!(pounds >= ready_weight::minLb)) return LoadSetup::BelowMinimum;
    if (pounds > kMaxTargetLb) return LoadSetup::Unsupported;
    return validProgression(progressionKg) ? LoadSetup::Ready : LoadSetup::InvalidProgression;
}

struct View {
    int selected = kOldSchool;
    int cursor = kOldSchool;
    int mask = kDefaultMask;
    int echoLevel = 0;
    bool showComplications = false;
    int countdownSeconds = 5;
    bool countdownEnabled = false; // RC32: sets start on pickup without a countdown unless turned on.
    bool firstLoadCheck = true;
    int eccentricPercent = 100;
    int draft = 0;

    LoadSetup loadSetup(double pounds) const {
        return checkLoadSetup(selected, pounds, perRepKg(), echoLevel, eccentricPercent, firstLoadCheck);
    }

    bool supportsPerRep() const { return perRepSlot() >= 0; }

    int perRepKg() const {
        const int slot = perRepSlot();
        return slot >= 0 ? perRepSteps[slot] : 0;
    }

    void setPerRepKg(int step) {
        const int slot = perRepSlot();
        if (slot >= 0 && validProgression(step)) perRepSteps[slot] = step;
    }

    // Preserve the original TUT, Pump, Old School and Echo fields.
    // The new upper three bits store the Balor (formerly TUT Beast) progression independently.
    int optionsPacked() const {
        int value = kOptionsFormat | ((perRepSteps[3] + 3) << 14) | (((eccentricPercent - 100) / 10) << 12);
        for (int i = 0; i < 3; ++i) value |= (perRepSteps[i] + 3) << (4 * i);
        return value;
    }

    void restoreOptions(int value) {
        const bool current = value >= kOptionsFormat && value < 2 * kOptionsFormat;
        if (!current && (value < 0 || value > 0x3fff)) value = 0x333;
        for (int i = 0; i < 3; ++i) perRepSteps[i] = decodeStep((value >> (4 * i)) & 15);
        eccentricPercent = 100 + 10 * ((value >> 12) & 3);
        perRepSteps[3] = current ? decodeStep((value >> 14) & 7) : perRepSteps[1];
    }

    const char* selectedName() const { return name(selected); }

    // Selection, visible modes and Echo level must survive an interrupted write together.
    int packed() const { return kModeFormat | mask | (selected << 6) | (echoLevel << 9); }

    int next(int from, int direction, int allowed) const {
        int index = 0;
        while (index < kCount && kPickerOrder[index] != from) ++index;
        for (int i = 0; i < kCount; ++i) {
            index = (index + direction + kCount) % kCount;
            const int id = kPickerOrder[index];
            if (allowed & (1 << id)) return id;
        }
        return selected;
    }

    void restore(int value) {
        mask = kDefaultMask;
        selected = kOldSchool;
        echoLevel = 0;
        if (value >= kModeFormat && value < 2 * kModeFormat && (value & kAll)) {
            mask = value & kAll;
            selected = (value >> 6) & 7;
            echoLevel = (value >> 9) & 3;
        } else if (value >= 0 && value < kModeFormat && (value & 31)) {
            mask = value & 31;
            selected = (value >> 5) & 7;
            echoLevel = (value >> 8) & 3;
            // Previously one visibility switch enabled both TUT variants.
            if (selected >= kTutBeast || !(mask & (1 << selected))) selected = firstVisible();
            if (mask & (1 << kTut)) mask |= 1 << kTutBeast;
            if (selected == kTut && (value & (1 << 10))) selected = kTutBeast;
        }
        if (selected >= kCount || !(mask & (1 << selected))) selected = firstVisible();
        cursor = selected;
    }

    bool toggleVisible() {
        const int bit = 1 << cursor;
        if (mask == bit) return false;
        mask ^= bit;
        if (!(mask & (1 << selected))) selected = firstVisible();
        return true;
    }

private:
    static int decodeStep(int encoded) { return encoded <= 6 ? encoded - 3 : 0; }

    int firstVisible() const {
        for (int id : kPickerOrder) if (mask & (1 << id)) return id;
        return kOldSchool;
    }

    int perRepSlot() const {
        switch (selected) {
            case kOldSchool: return 0;
            case kTut:       return 1;
            case kPump:      return 2;
            case kTutBeast:  return 3;
            default:         return -1;
        }
    }

    int perRepSteps[4] = {};
};
}  // namespace ready_modes
