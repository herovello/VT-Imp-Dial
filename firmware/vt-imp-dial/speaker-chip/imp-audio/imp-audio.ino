// V-T Imp Dial: speaker chip (ESP32-U4WDH on the Waveshare knob), version 3 (RC37).
//
// The knob's second chip has Classic Bluetooth, which the main ESP32-S3 lacks.
// This sketch turns it into a Bluetooth audio source for a speaker or AirPods
// and plays the rep counter: neutral beeps, or spoken counts 1-50 in a male
// (Kokoro "Michael") or female (Kokoro "Heart") voice.
//
// Link to the main chip (schematic): U4WDH GPIO18 <- S3 GPIO38, U4WDH GPIO23 -> S3 GPIO48.
// Commands from the dial, one per line at 115200 baud:
//   PING          -> "PONG IMP-AUDIO 3 <state> <name>"
//   BEEP          working-rep beep
//   WARM          warm-up rep beep (softer, higher)
//   SAY <m|f> <n> spoken count n (1-50); above 50 falls back to BEEP
//   PAIR          forget the speaker and search for 60 seconds
//   DISCONNECT    drop and forget the speaker; stay off until PAIR
//   VOL <0..100>  output volume
//   POWER <0|1>   RC37: Off keeps the saved speaker but turns Bluetooth off (no
//                 searching or reconnecting); On reconnects to it. Saved here too.
// State numbers: 0 off (no speaker), 1 searching, 2 connecting, 3 connected,
// 4 search ended without a speaker.
// Every event is also logged to the USB serial port (115200) for diagnosis.
//
// Build: board "ESP32 Dev Module" (esp32:esp32:esp32), Partition Scheme
// "Huge APP", library ESP32-A2DP (pschatzmann). Flash it with the knob's USB-C
// plug turned so the Mac sees /dev/cu.usbserial-* (the second chip).

#include <Arduino.h>
#include <Preferences.h>
#include "BluetoothA2DPSource.h"
#include <math.h>
#include "voice_clips.h"

constexpr int kLinkRx = 18, kLinkTx = 23;
constexpr int kSampleRate = 44100;
constexpr int kClipRate = 16000;
constexpr uint32_t kPairWindowMs = 60000;

enum State : int { Off = 0, Searching = 1, Connecting = 2, Connected = 3, NotFound = 4 };

BluetoothA2DPSource source;
HardwareSerial mainLink(2);
Preferences prefs;

static volatile int state = -1;
static String peerName;
static bool pairMode = false;
static bool started = false;
static uint32_t pairStartedAt = 0;

#define LOG(...) do { Serial.printf("[imp] " __VA_ARGS__); Serial.print('\n'); } while (0)

// ---- Sounds. The loop posts a request; the audio callback picks it up.
struct Tone { float hz; uint16_t ms; float level; };
static const Tone kBeep = {660, 90, 0.40f};
static const Tone kWarm = {880, 70, 0.22f};

struct Request { const Tone* tone; const uint8_t* clip; uint32_t length; };
static portMUX_TYPE requestLock = portMUX_INITIALIZER_UNLOCKED;
static Request pending{};
static volatile bool hasPending = false;

static Request playing{};
static uint32_t toneSample = 0;
static float phase = 0;
static uint32_t clipPos = 0;  // 16.16 fixed-point position in clip samples.
static const uint32_t kClipStep = uint32_t((uint64_t(kClipRate) << 16) / kSampleRate);

static inline int16_t ulawDecode(uint8_t b) {
    b = ~b;
    const int sign = b & 0x80, exponent = (b >> 4) & 7, mantissa = b & 0x0F;
    const int sample = (((mantissa << 3) + 0x84) << exponent) - 0x84;
    return int16_t(sign ? -sample : sample);
}

int32_t fillFrames(Frame* frames, int32_t count) {
    if (hasPending) {
        portENTER_CRITICAL(&requestLock);
        playing = pending;
        hasPending = false;
        portEXIT_CRITICAL(&requestLock);
        toneSample = 0; phase = 0; clipPos = 0;
    }
    for (int32_t i = 0; i < count; ++i) {
        int16_t value = 0;
        if (playing.tone) {
            const Tone& t = *playing.tone;
            const uint32_t total = uint32_t(t.ms) * kSampleRate / 1000;
            const uint32_t edge = kSampleRate / 200;  // 5 ms fade in and out, no clicks
            float env = 1.0f;
            if (toneSample < edge) env = float(toneSample) / edge;
            else if (total - toneSample < edge) env = float(total - toneSample) / edge;
            value = int16_t(32767.0f * t.level * env * sinf(phase));
            phase += 2.0f * float(M_PI) * t.hz / kSampleRate;
            if (phase > 2.0f * float(M_PI)) phase -= 2.0f * float(M_PI);
            if (++toneSample >= total) playing.tone = nullptr;
        } else if (playing.clip) {
            const uint32_t index = clipPos >> 16;
            if (index + 1 < playing.length) {
                const int32_t a = ulawDecode(playing.clip[index]);
                const int32_t b = ulawDecode(playing.clip[index + 1]);
                const int32_t frac = int32_t(clipPos & 0xFFFF);
                value = int16_t(a + (((b - a) * frac) >> 16));
                clipPos += kClipStep;
            } else {
                playing.clip = nullptr;
            }
        }
        frames[i].channel1 = value;
        frames[i].channel2 = value;
    }
    return count;
}

void post(const Tone* tone, const uint8_t* clip = nullptr, uint32_t length = 0) {
    if (state != Connected) return;
    portENTER_CRITICAL(&requestLock);
    pending = {tone, clip, length};
    hasPending = true;
    portEXIT_CRITICAL(&requestLock);
}

void report() {
    mainLink.printf("PONG IMP-AUDIO 3 %d %s\n", int(state), peerName.c_str());
}

void setState(int next) {
    if (state == next) return;
    state = next;
    LOG("state %d (0 off, 1 searching, 2 connecting, 3 connected, 4 none found), speaker '%s'",
        next, peerName.c_str());
    report();
}

// Accept the first audio device found while pairing.
bool acceptDevice(const char* name, esp_bd_addr_t, int rssi) {
    LOG("found audio device '%s' rssi %d%s", name, rssi, pairMode ? "" : " (not pairing, ignored)");
    if (!pairMode) return false;
    peerName = name;
    prefs.putString("peer", name);
    prefs.putBool("pair", false);
    pairMode = false;
    setState(Connecting);
    return true;
}

void restartWith(bool pair) {
    prefs.putBool("pair", pair);
    prefs.putString("peer", "");
    if (started) source.clean_last_connection();
    delay(100);
    ESP.restart();
}

void handle(const String& line) {
    if (line != "PING") LOG("from dial: %s", line.c_str());
    if (line == "PING") {
        report();
    } else if (line == "BEEP") {
        post(&kBeep);
    } else if (line == "WARM") {
        post(&kWarm);
    } else if (line.startsWith("SAY ") && line.length() >= 7) {
        const int voice = line.charAt(4) == 'f' ? 1 : 0;
        const int n = line.substring(6).toInt();
        if (n >= 1 && n <= 50) post(nullptr, kVoiceClips[voice][n - 1].data, kVoiceClips[voice][n - 1].length);
        else post(&kBeep);
    } else if (line == "PAIR") {
        prefs.putBool("on", true);  // Pairing turns the speaker on.
        mainLink.println("PAIRING");
        restartWith(true);
    } else if (line == "DISCONNECT") {
        if (started) source.disconnect();
        restartWith(false);
    } else if (line.startsWith("POWER ")) {
        const bool on = line.substring(6).toInt() != 0;
        if (on != prefs.getBool("on", true)) {
            prefs.putBool("on", on);
            LOG("speaker turned %s; restarting", on ? "on" : "off");
            if (!on && started) source.disconnect();
            delay(100);
            ESP.restart();  // The saved speaker stays; setup() decides whether Bluetooth starts.
        }
    } else if (line.startsWith("VOL ")) {
        const int v = constrain(line.substring(4).toInt(), 0, 100);
        if (v != prefs.getUChar("vol100", 60)) prefs.putUChar("vol100", uint8_t(v));
        if (started) source.set_volume(uint8_t(v * 127 / 100));
    }
}

void setup() {
    Serial.begin(115200);
    mainLink.begin(115200, SERIAL_8N1, kLinkRx, kLinkTx);
    prefs.begin("imp-audio", false);
    peerName = prefs.getString("peer", "");
    pairMode = prefs.getBool("pair", false);
    const bool powered = prefs.getBool("on", true);
    LOG("boot v3: saved speaker '%s', pairing %d, on %d", peerName.c_str(), pairMode ? 1 : 0, powered ? 1 : 0);
    if (!pairMode && (peerName.isEmpty() || !powered)) {
        // No speaker, or turned off (RC37), and no pairing asked for: Bluetooth stays off.
        setState(Off);
        mainLink.println("READY IMP-AUDIO 3");
        return;
    }
    source.set_local_name("Imp Dial");
    source.set_ssid_callback(acceptDevice);
    source.set_auto_reconnect(true);
    source.set_data_callback_in_frames(fillFrames);
    source.set_volume(uint8_t(prefs.getUChar("vol100", 60) * 127 / 100));
    source.set_on_connection_state_changed([](esp_a2d_connection_state_t st, void*) {
        LOG("bluetooth connection state %d", int(st));
        if (st == ESP_A2D_CONNECTION_STATE_CONNECTED) setState(Connected);
        else if (st == ESP_A2D_CONNECTION_STATE_CONNECTING) setState(Connecting);
        else if (st == ESP_A2D_CONNECTION_STATE_DISCONNECTED && state == Connected) setState(Connecting);
    });
    if (pairMode) { pairStartedAt = millis(); setState(Searching); }
    else setState(Connecting);
    source.start();
    started = true;
    mainLink.println("READY IMP-AUDIO 3");
}

void loop() {
    static String line;
    while (mainLink.available()) {
        const char c = char(mainLink.read());
        if (c == '\n' || c == '\r') {
            if (line.length()) handle(line);
            line = "";
        } else if (line.length() < 64) {
            line += c;
        }
    }
    if (pairMode && millis() - pairStartedAt > kPairWindowMs) {
        LOG("no speaker found in 60 s");
        pairMode = false;
        prefs.putBool("pair", false);
        setState(NotFound);
        // Stop searching by restarting into the off state. The dial keeps
        // showing "No speaker found" until the next Pair.
        delay(1500);
        ESP.restart();
    }
    // The library gives up after a few reconnect tries (AirPods in their case,
    // speaker off). Keep knocking on the saved speaker's door every 20 s.
    static uint32_t lastKnock = 0;
    if (started && !pairMode && state == Connecting && !peerName.isEmpty() && !source.is_connected() &&
        millis() - lastKnock > 20000) {
        lastKnock = millis();
        LOG("trying the saved speaker again");
        esp_bt_gap_cancel_discovery();
        source.reconnect();
    }
    static uint32_t last = 0;
    if (millis() - last > 10000) {
        last = millis();
        LOG("alive: state %d, speaker '%s'", int(state), peerName.c_str());
    }
    delay(5);
}
