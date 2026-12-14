#pragma once

#include <Arduino.h>
#include "ready_voice_intent.hpp"

#ifdef ARDUINO_ARCH_ESP32
#include <ESP_I2S.h>
#include <ESP_SR.h>
#include <mutex>
#include <driver/i2s_pdm.h>
#include <esp_attr.h>
#include <esp_partition.h>
#include <esp_system.h>
#include <freertos/FreeRTOS.h>
#endif

namespace ready_voice {

// The UI owns context changes and dispatch. The SR task can rearm a clock
// after a command or timeout while the UI is busy drawing.
static Context context;
struct Recognition {
    Intent word = Intent::None;
    const char* label = nullptr;
    uint32_t capturedAt = 0;
};
// A clock can receive more than one lap between UI polls. Changing context
// empties the queue atomically. Trainer and preview still accept one edge.
constexpr unsigned queueSize = 4;
static Recognition queue[queueSize];
static unsigned queueHead = 0, queued = 0;
static uint32_t contextSince = 0;
static bool watchStartedOnPage = false;
static bool started = false;
static bool healthy = false;
static bool armed = false;
constexpr uint32_t contextSettleMs = 1000;
constexpr uint32_t maxDeliveryAgeMs = 600;
constexpr uint32_t clockDeliveryAgeMs = 2000;

#ifdef ARDUINO_ARCH_ESP32
static std::mutex modeMutex;
static portMUX_TYPE voiceMux = portMUX_INITIALIZER_UNLOCKED;
struct Guard {
    Guard() { portENTER_CRITICAL(&voiceMux); }
    ~Guard() { portEXIT_CRITICAL(&voiceMux); }
};
#else
struct Guard {};
#endif

inline bool accepts(Intent candidate) {
    return allows(context.allowed, candidate);
}

inline bool runningWatchLap(Intent word) {
    return word == Intent::Lap && context.destination == Destination::Stopwatch && accepts(word);
}

inline const char* heardLabel(Intent word) {
    switch (word) {
        case Intent::Start: return "Heard: Start";
        case Intent::Stop: return "Heard: Stop";
        case Intent::Pause: return "Heard: Pause";
        case Intent::Repeat: return "Heard: Repeat";
        case Intent::Lap: return "Heard: Lap";
        case Intent::Reset: return "Heard: Reset";
        case Intent::Resume: return "Heard: Resume";
        default: return nullptr;
    }
}

inline void captureResult(Intent candidate, uint32_t now, const char* aliasLabel = nullptr) {
    bool localClock;
    {
        [[maybe_unused]] Guard guard;
        if (!armed || !healthy) return;
        armed = false;
        localClock = isClock(context.destination);
        // A user can open Stopwatch, tap Start and immediately say Lap.
        // Its next marker is local to that newly started stopwatch.
        const bool allowWord = now - contextSince >= contextSettleMs ||
                               (watchStartedOnPage && runningWatchLap(candidate));
        if (candidate != Intent::None && (localClock || accepts(candidate)) &&
            allowWord && queued < (localClock ? queueSize : 1u)) {
            queue[(queueHead + queued) % queueSize] =
                {candidate, aliasLabel ? aliasLabel : heardLabel(candidate), now};
            ++queued;
        }
    }
    if (!localClock) return;
#ifdef ARDUINO_ARCH_ESP32
    // The SDK's SR callback runs on a service task. Never wait there for a
    // UI mode change or for end() to join this callback.
    std::unique_lock<std::mutex> mode(modeMutex, std::try_to_lock);
    if (!mode.owns_lock()) return;
#endif
    {
        [[maybe_unused]] Guard guard;
        // The user can leave a clock or turn its microphone off between locks.
        if (!healthy || !isClock(context.destination) || context.allowed == Intent::None || armed) return;
        armed = true;
    }
#ifdef ARDUINO_ARCH_ESP32
    if (!ESP_SR.setMode(SR_MODE_COMMAND)) {
        Guard guard;
        healthy = armed = false;
        queued = 0;
    }
#endif
}

#ifdef ARDUINO_ARCH_ESP32
static I2SClass microphone;
// Some ESP-SR initialization errors assert inside the vendor library. Retain
// the in-progress marker across a warm reset so the UI can still boot and
// offer an intentional retry. A power-on starts a fresh hardware session.
static RTC_NOINIT_ATTR volatile uint32_t initSentinel;
static RTC_NOINIT_ATTR volatile uint32_t initSentinelInverse;
constexpr uint32_t initInProgress = 0x5352494EU;

// Arduino-ESP32 3.2.0 uses the English MultiNet5 pronunciation alphabet.
static const sr_cmd_t phrases[] = {
    {1, "Start",  "STnRT"},
    {2, "Stop",   "STnP"},
    {3, "Pause",  "PeZ"},
    {4, "Repeat", "RgPmT"},
    {5, "Lap",    "LaP"},
    {6, "Reset",  "RmSfT"},
    {7, "Resume", "RgZoM"},
    // Same command IDs for alternate American English vowels.
    {3, "PAUSE",  "PnZ"},
    {7, "RESUME", "RmZoM"},
    {8, "Freeze", "FRmZ"},
    {9, "Split",  "SPLgT"},
    // RC34: two-word forms for the clocks. MultiNet5 misses many one-syllable
    // words ("Lap", "Stop") said across a room; longer phrases give it more
    // to match. Same command IDs, so either form works on any page. Phonemes
    // follow the CMU pronunciations in the esp-sr G2P alphabet used above.
    {1, "Start timer",      "STnRT TiMk"},
    {2, "Stop timer",       "STnP TiMk"},
    {3, "Pause timer",      "PeZ TiMk"},
    {6, "Reset timer",      "RmSfT TiMk"},
    {7, "Resume timer",     "RgZoM TiMk"},
    {4, "Repeat timer",     "RgPmT TiMk"},
    {1, "Start stopwatch",  "STnRT STnPWnp"},
    {2, "Stop stopwatch",   "STnP STnPWnp"},
    {3, "Pause stopwatch",  "PeZ STnPWnp"},
    {6, "Reset stopwatch",  "RmSfT STnPWnp"},
    {7, "Resume stopwatch", "RgZoM STnPWnp"},
    {5, "Lap time",         "LaP TiM"},
    {5, "Next lap",         "NfKST LaP"},
    {1, "Start clock",      "STnRT KLnK"},
    {2, "Stop clock",       "STnP KLnK"},
    // RC36: two-word set commands. "Stop set" and "End set" are a spoken emergency stop.
    {1, "Start set",        "STnRT SfT"},
    {2, "Stop set",         "STnP SfT"},
    {2, "End set",          "fND SfT"},
};

inline void speechEvent(sr_event_t event, int command, int) {
    if (event == SR_EVENT_TIMEOUT) captureResult(Intent::None, millis());
    if (event == SR_EVENT_COMMAND) {
        constexpr Intent words[] = {Intent::Start, Intent::Stop, Intent::Pause, Intent::Repeat,
                                    Intent::Lap, Intent::Reset, Intent::Resume,
                                    Intent::Pause, Intent::Lap};
        const Intent heard = command >= 1 && command <= int(sizeof(words) / sizeof(words[0]))
            ? words[command - 1] : Intent::None;
        const char* alias = command == 8 ? "Heard: Freeze" : command == 9 ? "Heard: Split" : nullptr;
        captureResult(heard, millis(), alias);
    }
}

inline bool selectMicSlot(i2s_pdm_slot_mask_t slot) {
    i2s_pdm_rx_slot_config_t config =
        I2S_PDM_RX_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_MONO);
    config.slot_mask = slot;
    i2s_chan_handle_t channel = microphone.rxChan();
    return i2s_channel_disable(channel) == ESP_OK &&
           i2s_channel_reconfig_pdm_rx_slot(channel, &config) == ESP_OK &&
           i2s_channel_enable(channel) == ESP_OK;
}

inline bool measureMicSlot(i2s_pdm_slot_mask_t slot, uint32_t &activity) {
    if (!selectMicSlot(slot)) return false;
    int16_t pcm[256];
    activity = 0;
    // Discard old DMA frames and the settling transient, then compare AC
    // variation. The second slot may be flat or carry an inverted DC bias.
    for (unsigned block = 0; block < 10; ++block) {
        if (microphone.readBytes(reinterpret_cast<char *>(pcm), sizeof(pcm)) != sizeof(pcm))
            return false;
        if (block < 8) continue;
        for (unsigned i = 1; i < 256; ++i)
            activity += static_cast<uint32_t>(abs(int(pcm[i]) - int(pcm[i-1])));
    }
    return true;
}

inline bool beginHardware() {
    const esp_partition_t *model = esp_partition_find_first(
        ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_ANY, "model");
    uint32_t header = 0;
    if (!model || esp_partition_read(model, 0, &header, sizeof(header)) != ESP_OK ||
        header == 0 || header == UINT32_MAX || !psramFound()) return false;

    microphone.setPinsPdmRx(45, 46);
    microphone.setTimeout(160);
    if (!microphone.begin(I2S_MODE_PDM_RX, 16000, I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_MONO))
        return false;
    uint32_t left = 0, right = 0;
    if (!measureMicSlot(I2S_PDM_SLOT_LEFT, left) || !measureMicSlot(I2S_PDM_SLOT_RIGHT, right) ||
        (left == 0 && right == 0) ||
        !selectMicSlot(left >= right ? I2S_PDM_SLOT_LEFT : I2S_PDM_SLOT_RIGHT)) {
        microphone.end();
        return false;
    }
    ESP_SR.onEvent(speechEvent);
    if (ESP_SR.begin(microphone, phrases, sizeof(phrases) / sizeof(phrases[0]),
                     SR_CHANNELS_MONO, SR_MODE_OFF)) return true;
    microphone.end();
    return false;
}
#endif

inline bool available() {
    [[maybe_unused]] Guard guard;
    return started && healthy;
}

inline bool setEnabled(bool enabled, bool restoreAtBoot = false) {
    bool wasStarted;
    {
        [[maybe_unused]] Guard guard;
        if (enabled == started && (!enabled || healthy)) return true;
        wasStarted = started;
        healthy = armed = false;
        queued = 0;
        context = {};
    }
#ifdef ARDUINO_ARCH_ESP32
    if (wasStarted) {
        // On a stop failure leave the bus owned by the service. The next
        // toggle can retry; the eligibility gate is closed in the meantime.
        std::lock_guard<std::mutex> mode(modeMutex);
        if (!ESP_SR.end()) return false;
        microphone.end();
    }
#else
    (void)wasStarted;
#endif
    {
        [[maybe_unused]] Guard guard;
        started = false;
    }
    if (!enabled) return true;
#ifdef ARDUINO_ARCH_ESP32
    const bool previousInitInterrupted = initSentinel == initInProgress &&
                                         initSentinelInverse == ~initInProgress;
    if (restoreAtBoot && previousInitInterrupted && esp_reset_reason() != ESP_RST_POWERON)
        return false;
    initSentinel = initInProgress;
    initSentinelInverse = ~initInProgress;
    const bool began = beginHardware();
    initSentinel = 0;
    initSentinelInverse = 0;
    if (!began) return false;
#else
    (void)restoreAtBoot;
#endif
    {
        [[maybe_unused]] Guard guard;
        started = healthy = true;
        contextSince = millis();
    }
    return true;
}

inline void setContext(Intent allowed, uint32_t generation, Destination destination = Destination::Trainer,
                       bool followClockSpeech = false) {
    {
        [[maybe_unused]] Guard guard;
        if (!healthy || (context.allowed == allowed && context.generation == generation &&
                         context.destination == destination)) return;
        const bool sameClock = isClock(destination) && destination == context.destination &&
                               context.allowed != Intent::None && allowed != Intent::None;
        if (!sameClock) watchStartedOnPage = false;
        else if (destination == Destination::Stopwatch && accepts(Intent::Start) && allows(allowed, Intent::Lap))
            watchStartedOnPage = true;
        context = {allowed, generation, destination};
        // Speech already captured after an earlier clock command is still
        // ordered behind that command. poll() validates it against the new
        // state. A touch, expiry, page change or trainer transition clears it.
        if (!sameClock || !followClockSpeech) queued = 0;
        if (sameClock) return;
        contextSince = millis();
        armed = false;
    }
#ifdef ARDUINO_ARCH_ESP32
    std::lock_guard<std::mutex> mode(modeMutex);
    ESP_SR.setMode(SR_MODE_OFF);
    // A clock callback that began before setContext may have taken the
    // arm flag in the gap before we acquired modeMutex. OFF wins here.
    { Guard guard; armed = false; }
#endif
}

// The owner should only see the start prompt once fresh audio from this
// particular trainer context can produce a deliverable recognition.
inline bool readyForSpokenStart(uint32_t generation, uint32_t now) {
    [[maybe_unused]] Guard guard;
    return healthy && context.destination == Destination::Trainer && context.allowed == Intent::Start &&
           context.generation == generation && now - contextSince >= contextSettleMs;
}

inline Intent poll(uint32_t now, Recognition* observation = nullptr) {
    if (observation) *observation = {};
    Intent result = Intent::None;
    {
        [[maybe_unused]] Guard guard;
        if (!healthy || context.allowed == Intent::None) return Intent::None;
#ifdef ARDUINO_ARCH_ESP32
        now = millis();
#endif
        while (queued) {
            const Recognition rec = queue[queueHead];
            queueHead = (queueHead + 1) % queueSize;
            --queued;
            const auto maxAge = isClock(context.destination) ? clockDeliveryAgeMs : maxDeliveryAgeMs;
            const uint32_t age = now - rec.capturedAt;
            // A lap stores the recognition timestamp. A long redraw cannot
            // make it stale on the same timeline. Navigation or a manual
            // state change clears the queue, and millis ordering is reliable
            // within half of its 32-bit range.
            if (age > maxAge && !(runningWatchLap(rec.word) && age < 0x80000000u)) continue;
            if (observation) *observation = rec;
            if (accepts(rec.word)) {
                if (!isClock(context.destination)) return rec.word;
                result = rec.word;
            }
            break;
        }
        if (armed) return result;
    }
#ifdef ARDUINO_ARCH_ESP32
    std::lock_guard<std::mutex> mode(modeMutex);
#endif
    {
        [[maybe_unused]] Guard guard;
        if (!healthy || context.allowed == Intent::None || armed) return result;
        armed = true;
    }
#ifdef ARDUINO_ARCH_ESP32
    if (!ESP_SR.setMode(SR_MODE_COMMAND)) {
        Guard guard;
        healthy = armed = false;
        queued = 0;
        return Intent::None;
    }
#endif
    return result;
}

#ifndef ARDUINO_ARCH_ESP32
inline void onHostRecognition(Intent heard, uint32_t now) { captureResult(heard, now); }
#endif

} // namespace ready_voice
