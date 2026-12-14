#pragma once

// RC35/RC36: speaker and AirPods rep counter through the knob's second chip (ESP32-U4WDH),
// which has Classic Bluetooth. It runs speaker-chip/imp-audio and listens on a
// dedicated UART: S3 GPIO38 (TX) -> U4WDH GPIO18, U4WDH GPIO23 -> S3 GPIO48 (RX).
// Without that sketch on the second chip, nothing answers and cues are skipped.

#include <Arduino.h>
#include <cstring>

namespace ready_audio {

constexpr int txPin = 38, rxPin = 48;
constexpr uint32_t baud = 115200;
constexpr uint32_t pingEveryMs = 3000, answerTimeoutMs = 8000;

enum class Link : int { Off = 0, Searching = 1, Connecting = 2, Connected = 3, NotFound = 4 };

struct State {
    bool started = false;
    bool chipSeen = false;       // The chip answered recently.
    int version = 0;             // 1 = RC35 speaker sketch, 2 = RC36.
    Link link = Link::Off;
    bool searchFailed = false;   // The last Pair found nothing (shown until the next Pair).
    bool pairAsked = false;      // Pair sent; waiting for the chip to restart and search.
    char speaker[40]{};
    uint32_t lastPingMs = 0, lastAnswerMs = 0, pairAskedMs = 0;
    int volume = -1;             // Last volume sent; resent when the chip comes back.
    int wantVolume = 60;
    bool wantPower = true;       // RC37: Settings → Speaker Bluetooth.
    bool powerSent = false;      // Resent whenever the chip (re)starts.
    char line[96]{};
    size_t used = 0;
};
static State state;

#ifdef ARDUINO_ARCH_ESP32
inline HardwareSerial& port() { return Serial1; }
#endif

inline void begin(int volume, bool power = true) {
    state.wantVolume = volume;
    state.wantPower = power;
#ifdef ARDUINO_ARCH_ESP32
    port().begin(baud, SERIAL_8N1, rxPin, txPin);
    state.started = true;
#endif
}

inline void send(const char* text) {
#ifdef ARDUINO_ARCH_ESP32
    if (!state.started) return;
    port().print(text);
    port().print('\n');
#else
    (void)text;
#endif
}

inline bool ready() { return state.chipSeen && state.version >= 2 && state.wantPower && state.link == Link::Connected; }

// RC36 rep counter: mode 1 beeps, 2 male voice, 3 female voice.
inline void workingRep(int mode, unsigned rep) {
    if (!ready() || mode <= 0) return;
    if (mode == 1 || rep > 50) { send("BEEP"); return; }
    char text[16];
    std::snprintf(text, sizeof(text), "SAY %c %u", mode == 3 ? 'f' : 'm', rep);
    send(text);
}
inline void warmupRep(int mode) { if (ready() && mode > 0) send("WARM"); }

inline void pair() {
    // PAIR turns a version 3 chip on by itself; a separate POWER 1 would
    // restart the chip and lose the PAIR that follows.
    state.wantPower = true;
    state.powerSent = true;
    send("PAIR");
    state.link = Link::Searching;
    state.searchFailed = false;
    state.pairAsked = true;
    state.pairAskedMs = millis();
    state.speaker[0] = 0;
}
inline void disconnect() {
    send("DISCONNECT");
    state.link = Link::Off;
    state.searchFailed = false;
    state.pairAsked = false;
    state.speaker[0] = 0;
}
// RC37: Off keeps the paired speaker but stops all searching and reconnecting.
// Needs speaker chip version 3; older chips ignore it.
inline void sendPower() {
    if (!state.chipSeen) return;
    send(state.wantPower ? "POWER 1" : "POWER 0");
    state.powerSent = true;
}
inline void setPower(bool on) {
    state.wantPower = on;
    if (!on) state.link = Link::Off;
    sendPower();
}
inline void setVolume(int volume) {
    state.wantVolume = volume;
    if (!state.chipSeen || state.version < 2) return;
    char text[16];
    std::snprintf(text, sizeof(text), "VOL %d", volume);
    send(text);
    state.volume = volume;
}

inline void parse(const char* line) {
    // "PONG IMP-AUDIO <version> <state> <name...>"
    if (!std::strncmp(line, "PONG IMP-AUDIO", 14)) {
        const bool wasSeen = state.chipSeen;
        state.chipSeen = true;
        int version = 0, link = 0, consumed = 0;
        if (std::sscanf(line + 14, " %d %d %n", &version, &link, &consumed) >= 2) {
            state.version = version;
            std::snprintf(state.speaker, sizeof(state.speaker), "%s", line + 14 + consumed);
            if (version >= 2) {
                Link next = link >= 0 && link <= 4 ? Link(link) : Link::Off;
                // Right after Pair the chip restarts; ignore its old state until it searches.
                if (state.pairAsked && next != Link::Searching && millis() - state.pairAskedMs < 4000) return;
                if (next != Link::Off) state.pairAsked = false;
                if (next == Link::NotFound) state.searchFailed = true;
                if (next == Link::Searching || next == Link::Connecting || next == Link::Connected) state.searchFailed = false;
                if (next == Link::Off && state.pairAsked && millis() - state.pairAskedMs < 10000) return;  // Restarting into the search.
                state.link = next;
            } else {
                state.link = link ? Link::Connected : Link::Off;
            }
        }
        if (!wasSeen || state.volume != state.wantVolume) setVolume(state.wantVolume);
        if (!wasSeen || !state.powerSent) sendPower();
    } else if (!std::strncmp(line, "READY IMP-AUDIO", 15) || !std::strncmp(line, "PAIRING", 7)) {
        state.chipSeen = true;
        state.volume = -1;  // The chip restarted: send the volume again.
        state.powerSent = false;  // ...and the on/off setting.
    }
}

inline void service(uint32_t now) {
#ifdef ARDUINO_ARCH_ESP32
    if (!state.started) return;
    while (port().available()) {
        const int c = port().read();
        if (c < 0) break;
        if (c == '\n' || c == '\r') {
            if (state.used) {
                state.line[state.used] = 0;
                state.lastAnswerMs = now;
                parse(state.line);
            }
            state.used = 0;
        } else if (state.used + 1 < sizeof(state.line)) {
            state.line[state.used++] = char(c);
        }
    }
    if (now - state.lastPingMs >= pingEveryMs) {
        state.lastPingMs = now;
        send("PING");
    }
    if (state.chipSeen && now - state.lastAnswerMs > answerTimeoutMs) {
        state.chipSeen = false;
        state.link = Link::Off;
    }
#else
    (void)now;
#endif
}

// One status line for the Speaker page and the menu hint.
inline const char* describe(char* out, size_t size) {
    const char* name = state.speaker[0] ? state.speaker : "speaker";
    if (!state.chipSeen) std::snprintf(out, size, "Speaker chip not installed");
    else if (state.version < 2) std::snprintf(out, size, "Reinstall the speaker chip");
    else if (!state.wantPower && state.version < 3) std::snprintf(out, size, "Reinstall the speaker chip to turn it off");
    else if (!state.wantPower) std::snprintf(out, size, "Speaker Bluetooth off");
    else switch (state.link) {
        case Link::Connected: std::snprintf(out, size, "Connected: %s", name); break;
        case Link::Connecting: std::snprintf(out, size, "Connecting to %s", name); break;
        case Link::Searching: std::snprintf(out, size, "Searching: put speaker in pairing mode"); break;
        default: std::snprintf(out, size, state.searchFailed ? "No speaker found. Tap Pair to retry" : "No speaker. Tap Pair"); break;
    }
    return out;
}
}  // namespace ready_audio
