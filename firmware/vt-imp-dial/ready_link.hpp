#pragma once

#include <NimBLEDevice.h>
#include <Preferences.h>
#include "ready_old_school.hpp"
#include "ready_echo.hpp"
#include "ready_workout.hpp"
#include "ready_pairing.hpp"
#include "ready_fault.hpp"
#include "ready_motion.hpp"
#include "ready_pickup.hpp"
#include "ready_relative_pickup.hpp"
#include "ready_pickup_report.hpp"
#include "ready_voice_intent.hpp"
#include "ready_trainer_observer.hpp"
#include "ready_reps.hpp"
#include "ready_stall.hpp"
#include "ready_set_trace.hpp"
#include "ready_set_report.hpp"
#include "ready_led_colors.hpp"
#include "ready_link_bench.hpp"
#include "ready_perf.hpp"
#include "ready_set_history.hpp"
#include "ready_set_insight.hpp"
#include <algorithm>
#include <array>
#include <atomic>
#include <cstdint>
#include <cstring>
#include <cstdlib>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <freertos/task.h>

enum class ReadyLinkStatus { Searching, Connecting, Connected, Unavailable };
enum class ReadyLedStatus { Unset, Pending, Sent, Failed };

namespace ready_link {
static std::atomic<ReadyLinkStatus> status{ReadyLinkStatus::Searching};
static TaskHandle_t worker = nullptr;
static SemaphoreHandle_t wake = nullptr;
static const NimBLEUUID uartService("6e400001-b5a3-f393-e0a9-e50e24dcca9e");
static const NimBLEUUID uartRx("6e400002-b5a3-f393-e0a9-e50e24dcca9e");

static const NimBLEUUID repsUuid("8308f2a6-0875-4a94-a86f-5c5c5e1b068a");
static const NimBLEUUID monitorUuid("90e991a6-c548-44ed-969b-eb541014eae3");

static portMUX_TYPE repLock = portMUX_INITIALIZER_UNLOCKED;
static ready_reps::View reps;
static ready_reps::TrainerObserver trainer;
static ready_load::Tracker loadTracker;
static ready_insight::Tracker insight;   // RC33: range, short reps, loading, slowing, balance.
static uint32_t trainerTops = 0;          // RC33: the trainer's free-running top counter.
static uint32_t insightPublishedMs = 0;
// RC34: Stop at top (rep target, 0 = off) and Speed auto-end, set by the UI.
static std::atomic<int> stopAtTopReps{0};
static std::atomic<bool> speedAutoEnd{true};
static int setMode = 0;           // Mode captured for the running set.
static bool autoEndSent = false;  // One automatic stop per set.
inline bool stopAtTopAllowed() {
    return setMode != ready_modes::kEcho && setMode != ready_modes::kEccentricOnly;
}
static uint32_t lastLoadMs = 0;
// RC31: monitor reads now arrive many times a second. Publish the live load
// to the screen at a steady rate so it cannot crowd out rep updates.
static uint32_t loadPublishedMs = 0;
constexpr uint32_t loadPublishMs = 100;
static bool usbTraceEnabled = false;
static ready_set_trace::Snapshot usbTrace;

// Called only when the characteristic is about to issue the start write.
// Preserve the actual encoded fields for comparison with the requested setting.
inline void traceActivation(const uint8_t* frame, size_t size) {
    portENTER_CRITICAL(&repLock);
    if (usbTraceEnabled && usbTrace.set) {
        usbTrace.opcode = frame[0];
        if (size == 96) {
            usbTrace.romA = frame[5];
            usbTrace.romB = frame[6];
            std::memcpy(&usbTrace.wireKg, frame + 0x58, sizeof(float)); // S3 little endian.
        } else if (size == 32) {
            usbTrace.romA = frame[4];
        }
    }
    portEXIT_CRITICAL(&repLock);
}

static uint32_t countRevision = 0;
static uint32_t connectionEpoch = 0;
static std::atomic<uint32_t> validRepNotifications{0};
static bool countable = false;
static ready_bench::Session bench;
constexpr const char* benchDetail = "Bluetooth check in progress";
using ready_reps::Phase;
using ready_reps::Source;
static bool pickupEnabled = false;
static uint32_t setupGeneration = 0;
static bool cleanEnd = false, startWriteIssued = false;
static bool voiceStartEnabled = false, voiceStopEnabled = false;
static bool voiceAvailable = false, voiceStartPending = false;
static uint32_t voiceGeneration = 0, voiceRequestAt = 0;
static ready_workout::Selection selection;
// Completions are delivered independently of dock measurements and reconnects.
static ready_reps::View pendingFinish;
static bool finishPublished = false;
static bool clearingJournal = false;
static bool resetStopBudget = false;
static const char* readyDetail = "Waiting for trainer";
// Only the BLE worker uses the journal or performs a machine write. A reset
// or power loss after the commit must go through RESET and physical clearance.
static Preferences journal;
static bool journalReady = false;
using ready_set_report::Cause;
using ReportWrite = ready_set_report::Write;
static ready_set_report::Saved setReports;
static uint32_t reportRevision = 0, savedReportRevision = 0, reportRequestMs = 0, reportWriteAt = 0;
static bool reportLoaded = false, reportReadError = false, reportWriteFailed = false, reportOpen = false;
// RC32: report history (last 10 sets, stuck screens). Worker-owned flash writes.
static ready_set_history::Saved history;
static ready_set_history::Stuck liveCheck;
static Preferences historyStore;
static uint32_t historyRevision = 0, savedHistoryRevision = 0, historyWriteAt = 0;
static uint32_t historyBaseMs = 0, pendingSinceMs = 0;
static bool historyReady = false, historyLoaded = false, historyReadError = false, historyWriteFailed = false;

static ready_fault::Record lastFault;
static std::atomic<uint32_t> faultRevision{0};
static ready_fault::Temperatures liveTemps;   // RC35: latest diagnostic temperatures.
static uint32_t liveTempsAt = 0;
static uint32_t savedFaultRevision = 0, faultWriteAt = 0;
static bool faultWriteFailed = false, faultStoreLoaded = false;
// All Preferences writes and BLE calls belong to the BLE worker. repLock makes
// accepting a picker action atomic with checking the workout phase and disarming pickup.
static ready_pairing::View pairView;
static ready_pairing::Request pairRequest;
static ready_pairing::Config pairConfig;
static bool manualConnect = false;
static bool recoveryPending = false;
static bool pairLoaded = false;

inline bool pairingLocked() { // caller holds repLock
    return recoveryPending || reps.bootStopPending || reps.phase != Phase::Idle ||
           reps.source != Source::Idle || clearingJournal;
}

inline void publishConfigLocked() {
    ready_pairing::copyName(pairView.trainer, pairConfig.name);
    pairView.autoConnect = pairConfig.automatic;
    pairView.paused = !recoveryPending && (pairConfig.manualHold ||
        (!pairView.connectedTrainer[0] && !pairConfig.automatic && !manualConnect));
}

constexpr uint32_t cableTestSeconds = 8;

inline uint32_t nowMs() {
    return static_cast<uint32_t>(xTaskGetTickCount()) * portTICK_PERIOD_MS;
}

using PickupStage = ready_pickup_report::Stage;
using PickupReason = ready_pickup_report::Reason;
static ready_pickup_report::Saved pickupReport;
static Preferences pickupStore;
static SemaphoreHandle_t pickupWake = nullptr;
static TaskHandle_t pickupWriter = nullptr;
static bool pickupStoreReady = false, pickupReportLoaded = false, pickupReadError = false;
static bool setupStoreUnavailable = false;
static bool pickupWriteFailed = false, pickupWriterFailed = false, pickupQueued = false;
static uint32_t savedPickupEvent = 0, savedPickupReset = 0, pickupLastWriteAt = 0;
static bool pickupWriteAttempted = false;

// The BLE worker opens and restores this separate namespace once, before pickup
// runs. Only the background diagnostic writer uses its handle after that point.
inline void loadPickupReport() {
    if (pickupReportLoaded) return;
    ready_pickup_report::Saved restored;
    const bool opened = pickupStore.begin("imp-pickup-log", false);
    const bool usable = opened && (!pickupStore.isKey("snapshot-v1") ||
        (pickupStore.getBytesLength("snapshot-v1") == sizeof(restored) &&
         pickupStore.getBytes("snapshot-v1", &restored, sizeof(restored)) == sizeof(restored) && restored.valid()));
    portENTER_CRITICAL(&repLock);
    if (usable) {
        pickupReport = restored;
        savedPickupEvent = restored.latest.number;
        savedPickupReset = restored.reset.number;
    }
    pickupStoreReady = opened;
    pickupReadError = !usable;
    pickupReportLoaded = true;
    portEXIT_CRITICAL(&repLock);
}

inline void notePickupLocked(PickupStage from, PickupStage to, PickupReason reason, bool reset = false,
                             vitruvian::CablePositions travel = {-1, -1}) {
    pickupReport.record(from, to, reason, setReports.latest.number, travel, reset);
}

inline bool pickupWriteDueLocked() {
    const bool canSave = reps.phase == Phase::Idle || reps.phase == Phase::StopSent;
    const bool firstReset = pickupReport.reset.number && !savedPickupReset && !pickupWriteFailed;
    return pickupStoreReady && pickupReport.latest.number != savedPickupEvent && canSave &&
           (!pickupWriteAttempted || firstReset || nowMs() - pickupLastWriteAt >= 5000);
}

inline void servicePickupReportStore() {
    portENTER_CRITICAL(&repLock);
    if (!pickupWriteDueLocked()) {
        pickupQueued = false;
        portEXIT_CRITICAL(&repLock);
        return;
    }
    const auto snapshot = pickupReport;
    pickupWriteAttempted = true;
    pickupLastWriteAt = nowMs();
    portEXIT_CRITICAL(&repLock);
    const bool success = pickupStore.putBytes("snapshot-v1", &snapshot, sizeof(snapshot)) == sizeof(snapshot);
    portENTER_CRITICAL(&repLock);
    pickupWriteFailed = !success;
    if (success) {
        savedPickupEvent = snapshot.latest.number;
        savedPickupReset = snapshot.reset.number;
        pickupReadError = false;
    }
    pickupQueued = false;
    portEXIT_CRITICAL(&repLock);
}

inline void runPickupWriter(void*) {
    for (;;) {
        if (xSemaphoreTake(pickupWake, UINT32_MAX) == pdTRUE) servicePickupReportStore();
    }
}

inline void schedulePickupReport() {
    portENTER_CRITICAL(&repLock);
    const bool notify = pickupWriter && !pickupQueued && pickupWriteDueLocked();
    if (notify) pickupQueued = true;
    portEXIT_CRITICAL(&repLock);
    if (notify) xSemaphoreGive(pickupWake);
}

// RC32: the history entry for the set in progress or just finished, or null.
inline ready_set_history::Entry* historyEntryLocked() {
    auto& e = history.sets[history.head % ready_set_history::kSets];
    return e.number && e.number == setReports.latest.number ? &e : nullptr;
}
inline uint32_t historyClockLocked() { return nowMs() - historyBaseMs; }

// Caller holds repLock. Only the worker writes the atomic two-record blob.
inline void markReportChangedLocked() {
    if (setReports.latest.interrupted()) setReports.interrupted = setReports.latest;
    ++reportRevision;
    if (auto* h = historyEntryLocked()) {
        const auto& r = setReports.latest;
        h->flags = r.flags;
        h->startAck = static_cast<uint8_t>(r.start);
        h->stopAck = static_cast<uint8_t>(r.stop);
        h->stopAttempts = r.attempts;
        h->cause = static_cast<uint8_t>(r.cause);
        ++historyRevision;
    }
}

inline void beginReportLocked(const ready_workout::Selection& workout, uint32_t requestedAt) {
    const uint32_t next = setReports.latest.number + 1;
    auto& r = setReports.latest;
    r = {};
    r.number = next ? next : 1;
    std::snprintf(r.firmware, sizeof(r.firmware), "%s", ready_bluetooth_ui::firmware);
    r.mode = static_cast<uint8_t>(workout.mode);
    r.spoken = reps.spokenStart;
    r.stallSeconds = static_cast<uint8_t>(workout.stallSeconds);
    reportRequestMs = requestedAt;
    reportOpen = true;
    // RC32: open a new history entry. Its timeline counts from the pickup.
    history.head = (history.head + 1) % ready_set_history::kSets;
    auto& h = history.sets[history.head];
    h = {};
    h.number = r.number;
    std::memcpy(h.firmware, r.firmware, sizeof(h.firmware));
    h.mode = r.mode;
    h.spoken = r.spoken;
    h.countdownOn = workout.countdownEnabled;
    h.countdownSeconds = static_cast<uint8_t>(workout.seconds);
    h.targetTenthLb = ready_set_history::clampU16(static_cast<uint32_t>(workout.targetLb * 10 + 0.5));
    historyBaseMs = requestedAt;
    h.startRequestMs = historyClockLocked();
    markReportChangedLocked();
}

inline void recordEndLocked(Cause cause, bool deck, uint32_t age = ready_set_report::unknown,
                            uint32_t bytes = ready_set_report::unknown, ready_set_report::GapTiming gap = {},
                            uint32_t finalReadNotifications = ready_set_report::unknown) {
    auto& r = setReports.latest;
    if (!reportOpen || r.cause != Cause::None) return;
    r.cause = cause;
    r.phase = reps.phase;
    r.elapsedMs = nowMs() - reportRequestMs;
    r.warmup = reps.warmup;
    r.warmupGoal = static_cast<uint8_t>(std::min<uint32_t>(reps.warmupTarget, UINT8_MAX));
    r.working = reps.working;
    r.priorSampleAge = age;
    r.frameBytes = bytes;
    r.gap = gap;
    r.finalReadRepNotifications = finalReadNotifications;
    if (deck) r.flags |= ready_set_report::DeckRequired;
    if (auto* h = historyEntryLocked()) {
        h->endMs = historyClockLocked();
        h->warmup = ready_set_history::clampU16(reps.warmup);
        h->warmupGoal = ready_set_history::clampU16(reps.warmupTarget);
        h->working = ready_set_history::clampU16(reps.working);
    }
    markReportChangedLocked();
}

inline void noteReportFlagLocked(uint8_t flags) {
    if (!reportOpen || (setReports.latest.flags & flags) == flags) return;
    setReports.latest.flags |= flags;
    markReportChangedLocked();
}

inline void loadSetReports(bool unresolved) {
    if (reportLoaded || !journalReady) return;
    ready_set_report::Saved restored;
    const bool exists = journal.isKey(ready_set_report::storageKey);
    const bool usable = !exists || restored.load(journal);
    portENTER_CRITICAL(&repLock);
    reportReadError = !usable;
    if (usable) {
        setReports = restored;
        // Bind only an outstanding diagnostic to the independent safety journal.
        // Legacy unreported loads and completed reports remain unattached.
        const bool pending = restored.latest.number && !(restored.latest.flags & ready_set_report::Cleared);
        if (pending && restored.latest.cause == Cause::None) {
            // The only pre-stop persistent record is from before activation.
            // After reboot, never infer that resistance loaded or a rep occurred.
            setReports.latest.cause = Cause::Restarted;
            markReportChangedLocked();
        }
        if (pending && unresolved) {
            reportOpen = true;
            noteReportFlagLocked(ready_set_report::RebootRecovery | ready_set_report::DeckRequired);
        }
    }
    reportLoaded = true;
    portEXIT_CRITICAL(&repLock);
}

// Pre-start writes occur in the existing recovery-journal turn, before a fresh
// start gate. End writes follow the stop attempt. A failure only affects logging.
inline void persistSetReport(bool preStart = false) {
    if (!journalReady) return;
    const uint32_t now = nowMs();
    portENTER_CRITICAL(&repLock);
    const uint32_t revision = reportRevision;
    const bool controlBusy = reps.phase == Phase::Starting || reps.phase == Phase::Active || reps.phase == Phase::Stopping;
    const bool mayWrite = !controlBusy || (preStart && reps.phase == Phase::Starting);
    const bool write = reportLoaded && revision != savedReportRevision && mayWrite &&
                       (!reportWriteFailed || now - reportWriteAt >= 5000);
    if (!write) {
        portEXIT_CRITICAL(&repLock);
        return;
    }
    const auto data = setReports;
    portEXIT_CRITICAL(&repLock);
    const bool saved = journal.putBytes(ready_set_report::storageKey, &data, sizeof(data)) == sizeof(data);
    portENTER_CRITICAL(&repLock);
    reportWriteFailed = !saved;
    reportWriteAt = now;
    if (saved) {
        reportReadError = false;
        savedReportRevision = revision;
    }
    portEXIT_CRITICAL(&repLock);
}

inline bool voiceCanEnd(Phase phase) {
    return phase == Phase::Countdown || phase == Phase::Starting || phase == Phase::Active;
}

// A result belongs to one held pickup or one set. A selection change, release,
// disconnect, or exit from Ready invalidates recognition already in flight.
inline void clearVoiceLocked() {
    ++voiceGeneration;
    voiceStartPending = false;
    reps.voicePrompt = ready_reps::VoicePrompt::None;
}

inline ready_voice::Intent voiceIntentLocked() {
    using ready_voice::Intent;
    if (!voiceAvailable || !countable || reps.bootStopPending || bench.current) return Intent::None;
    if (voiceStopEnabled && reps.source == Source::Trainer && voiceCanEnd(reps.phase)) return Intent::Stop;
    if (voiceStartEnabled && pickupEnabled && reps.phase == Phase::Idle && reps.source == Source::Idle &&
        !recoveryPending && !pairView.busy && reps.voicePrompt == ready_reps::VoicePrompt::Speak)
        return Intent::Start;
    return Intent::None;
}

// All callers hold repLock. Invalidate any outstanding activation recognition or
// monitor read and require a newly learned resting pose before pickup can resume.
inline void closeBenchLocked(const char* reason, uint32_t now) {
    if (!bench.current) return;
    auto& window = bench.windows[bench.current - 1];
    window.interrupt(reason, now);
    if (bench.current == 1 && window.state == ready_bench::State::Complete &&
        bench.windows[1].state == ready_bench::State::Idle) {
        bench.windows[1].state = ready_bench::State::Interrupted;
        bench.windows[1].reason = reason;
    }
    bench.current = 0;
    ++countRevision;
    ++setupGeneration;
    clearVoiceLocked();
    reps.armed = false;
    reps.pickupPrompt = ready_reps::PickupPrompt::None;
    reps.pickupBlocker = nullptr;
    readyDetail = "Waiting for cable data";
}

inline void idleLocked() {
    reportOpen = false;
    clearVoiceLocked();
    ++countRevision;
    trainer.endPickup();
    loadTracker = {};
    reps = {};
    ++setupGeneration;
    finishPublished = false;
    readyDetail = "Waiting for cable data";
}

inline void setPhaseLocked(Phase phase) {
    if (voiceCanEnd(reps.phase) != voiceCanEnd(phase)) clearVoiceLocked();
    if (reps.phase == Phase::Active && (phase == Phase::Stopping || phase == Phase::StopUnknown)) {
        reps.ended = true;
        reps.endedMs = nowMs();
    }
    if (reps.phase == Phase::Active && phase != Phase::Active) {
        reps.insightSummary = insight.summary();
        reps.insight = {};
        if (auto* h = historyEntryLocked()) {
            const auto& s = reps.insightSummary;
            h->shortReps = s.shortReps;
            h->avgRangePercent = s.avgRangePercent;
            h->speedDropPercent = s.speedDropPercent;
            h->fullWeightRep = s.fullWeightRep;
            h->leftPercent = s.leftPercent;
            h->rangeBottomMm = s.bottomMm;
            h->rangeTopMm = s.topMm;
            h->countTickMm = s.tickMm;
            h->trainerTop10 = s.trainerTop10;
            h->trainerBottom10 = s.trainerBottom10;
            h->baselineMcv = s.baselineMcv;
            h->lastMcv = s.lastMcv;
            h->baselineRep = s.baselineRep;
            h->maxLossPercent = s.maxLossPercent;
            h->topReadyMm = s.topReadyMm;
            h->topReadySeen = s.topReadySeen;
            h->slowStreakAtEnd = insight.view().slowStreak;
        }
        ready_perf::endSet(nowMs());
        // RC32: keep this set's speed with its history entry.
        if (auto* h = historyEntryLocked()) {
            using ready_set_history::clampU16;
            const auto w = ready_perf::lastSetWindow();
            h->setSeconds10 = clampU16((w.endedMs - w.startedMs) / 100);
            h->reads = clampU16(w.reads);
            h->fresh = clampU16(w.fresh);
            h->failedReads = clampU16(w.failed);
            h->gapsRiddenOut = static_cast<uint8_t>(w.toleratedGaps > 255 ? 255 : w.toleratedGaps);
            h->longestGapMs = clampU16(w.longestFreshGapMs);
            h->readAvgMs = clampU16(w.readMs.avg());
            h->readMaxMs = clampU16(w.readMs.max);
            h->repScreenAvgMs = clampU16(w.repToScreenMs.avg());
            h->repScreenMaxMs = clampU16(w.repToScreenMs.max);
            const auto& f = w.frameUs[ready_perf::HomeSet].n ? w.frameUs[ready_perf::HomeSet] : w.frameUs[ready_perf::Home];
            h->frameAvgTenthMs = clampU16(f.avg() / 100);
            h->frameMaxTenthMs = clampU16(f.max / 100);
            h->uiStallMs = clampU16(w.maxLoopGapMs);
            int rssi = 0;
            ready_perf::connection(h->connInterval, rssi);
            // RC33: average and worst of the once-a-second samples, if any.
            h->rssi = static_cast<int16_t>(w.rssiNeg.n ? -int(w.rssiNeg.avg()) : rssi);
            h->rssiWorst = static_cast<int8_t>(w.rssiNeg.n ? -int(w.rssiNeg.max) : rssi);
            ++historyRevision;
        }
    }
    if (phase != Phase::Active) reps.pendingRep = false;
    reps.phase = phase;
    reps.pickupPrompt = ready_reps::PickupPrompt::None;
    reps.pickupBlocker = nullptr;
    reps.source = Source::Trainer;
    reps.armed = false;
    if (phase != Phase::Active) {
        loadTracker = {};
        reps.load = {};
    }
    if (phase == Phase::Starting) {
        insight.reset();
        reps.insightSummary = {};
    }
    if (phase != Phase::Countdown) reps.setupSeconds = 0;
    if (phase != Phase::Active && phase != Phase::Starting) trainer.endPickup();
}

inline PickupReason pickupControlReason(Cause cause) {
    if (cause == Cause::SelectionChanged) return PickupReason::Selection;
    if (cause == Cause::VoiceSettingsChanged) return PickupReason::VoiceSettings;
    if (cause == Cause::TouchStop) return PickupReason::Touch;
    if (cause == Cause::VoiceStop) return PickupReason::VoiceStop;
    return PickupReason::Disabled;
}

inline void cancelOrStopLocked(bool explicitEnd = false, Cause cause = Cause::PickupDisabled,
                               uint32_t age = ready_set_report::unknown, uint32_t bytes = ready_set_report::unknown,
                               PickupReason pickupCause = PickupReason::Disabled,
                               vitruvian::CablePositions travel = {-1, -1}) {
    switch (reps.phase) {
    case Phase::Countdown:
        if (!reps.spokenStart) {
            // Control changes close the attempt, but do not replace the last
            // sensor-driven reset the owner is trying to diagnose.
            const bool sensorReset = pickupCause != PickupReason::Disabled;
            notePickupLocked(PickupStage::Countdown, PickupStage::Learning,
                             sensorReset ? pickupCause : pickupControlReason(cause), sensorReset, travel);
        }
        idleLocked();
        break;
    case Phase::Starting:
        // If no activation was dispatched, a clean RESET can reconcile the
        // in-progress journal and the next intentional raised setup is valid.
        cleanEnd = !startWriteIssued;
        recordEndLocked(cause, !cleanEnd, age, bytes);
        setPhaseLocked(Phase::Stopping);
        break;
    case Phase::Active:
        cleanEnd = explicitEnd;
        recordEndLocked(cause, !cleanEnd, age, bytes);
        setPhaseLocked(Phase::Stopping);
        break;
    default: break;
    }
}

// RC34: Stop at top credits the rep on screen at the top, as Phoenix's
// RepCounterFromMachine does with stopAtTop, because the trainer only confirms
// it at the bottom and the stop comes first.
inline void creditTopRepLocked() {
    const uint32_t working = reps.working + 1;
    loadTracker.finishRep(1);
    reps.load = loadTracker.view();
    loadPublishedMs = nowMs();
    reps.review.complete(working, reps.load.lastRep);
    reps.working = working;
    reps.pendingRep = false;
    ready_perf::noteRep(nowMs());
    if (auto* h = historyEntryLocked()) {
        h->working = ready_set_history::clampU16(working);
        h->lastRepMs = historyClockLocked();
        ++historyRevision;
    }
}

inline void receiveTrainerCounts(uint32_t epoch, const uint8_t* data, size_t size) {
    ready_reps::Counts packet{};
    if (!ready_reps::decode(data, size, packet)) return;
    portENTER_CRITICAL(&repLock);
    if (!countable || connectionEpoch != epoch) {
        portEXIT_CRITICAL(&repLock);
        return;
    }
    validRepNotifications.fetch_add(1, std::memory_order_relaxed);
    trainerTops = packet.top;
    if (size >= 16 && reps.phase == Phase::Active) {
        float top, bottom;
        std::memcpy(&top, data + 8, sizeof(top));
        std::memcpy(&bottom, data + 12, sizeof(bottom));
        if (size >= 24) insight.trainerRange(top, bottom);
    }
    if (usbTraceEnabled && usbTrace.set && trainer.active()) {
        ++usbTrace.repMessages;
        usbTrace.repAt = nowMs();
        usbTrace.raw = packet;
    }
    const bool credited = trainer.observe(packet);
    if (trainer.active() && (reps.phase == Phase::Starting || reps.phase == Phase::Active)) {
        const auto latest = trainer.latest();
        if (latest.working > reps.working) {
            if (nowMs() - lastLoadMs > ready_motion::Counter::maxGapMs) loadTracker.gap();
            loadTracker.finishRep(latest.working - reps.working);
            reps.load = loadTracker.view();
            loadPublishedMs = nowMs();
            reps.review.complete(latest.working, reps.load.lastRep);
        }
        // RC31: Phoenix shows the next working rep at the top of the movement
        // and confirms it when the trainer's count arrives at the bottom.
        const bool pending = reps.phase == Phase::Active && latest.pending;
        if (latest.warmup != reps.warmup || latest.working != reps.working ||
            latest.warmupTarget != reps.warmupTarget || pending != reps.pendingRep)
            ready_perf::noteRep(nowMs());
        if (auto* h = historyEntryLocked()) {
            const uint32_t at = historyClockLocked();
            if (latest.warmup && h->firstWarmupMs == ready_set_history::none) h->firstWarmupMs = at;
            if (latest.working && h->firstWorkingMs == ready_set_history::none) h->firstWorkingMs = at;
            if (latest.warmup != reps.warmup || latest.working != reps.working) h->lastRepMs = at;
            if (pending && !reps.pendingRep) {
                if (h->pendingShown < UINT8_MAX) ++h->pendingShown;
                pendingSinceMs = nowMs();
            } else if (!pending && reps.pendingRep) {
                const uint16_t held = ready_set_history::clampU16(nowMs() - pendingSinceMs);
                if (held > h->pendingMaxMs) h->pendingMaxMs = held;
            }
            h->warmup = ready_set_history::clampU16(latest.warmup);
            h->warmupGoal = ready_set_history::clampU16(latest.warmupTarget);
            h->working = ready_set_history::clampU16(latest.working);
            ++historyRevision;
        }
        reps.warmup = latest.warmup;
        reps.warmupTarget = latest.warmupTarget;
        reps.working = latest.working;
        const bool newTop = pending && !reps.pendingRep;
        reps.pendingRep = pending;
        if (credited) reps.status = ready_reps::Status::Receiving;
        // RC34: Stop at top. The grey rep at the top of the target rep completes
        // the set; the dial sends the normal stop (the trainer stays in unlimited reps).
        const int target = stopAtTopReps.load(std::memory_order_relaxed);
        if (newTop && target > 0 && !autoEndSent && stopAtTopAllowed() &&
            reps.working + 1 >= static_cast<uint32_t>(target)) {
            autoEndSent = true;
            creditTopRepLocked();
            cancelOrStopLocked(true, Cause::StopAtTop);
        }
    }
    portEXIT_CRITICAL(&repLock);
}

struct CountConnection {
    explicit CountConnection(uint32_t epoch) : epoch(epoch) {}
    const uint32_t epoch;
    uint32_t revision = 0;
    NimBLERemoteCharacteristic* monitor = nullptr;
    NimBLERemoteCharacteristic* diagnostic = nullptr;
    bool diagnosticLookup = false, diagnosticSubscribed = false, diagnosticRead = false;
    uint32_t diagnosticReadAt = 0;
    bool subscribed = false;
    bool canWriteWorkout = false;
    unsigned subscribeAttempts = 0;
    TickType_t lastSubscribeAttempt = 0;
    uint32_t setupStartedMs = 0;
    ready_motion::Counter motion;
    ready_pickup::Detector pickup;
    ready_relative::Pickup relative;
    ready_workout::StartingPose pose, stoppedPose, deckReturn;
    vitruvian::CablePositions voiceAnchor{};
    bool nativeDeparture = false;
    uint32_t preparedGeneration = 0;
    bool motionPickupTracked = false;
    bool lastIdleQuietAtPark = false, confirmingPark = false;
    vitruvian::CablePositions parkToConfirm{};
    ready_workout::StartingPose parkConfirmation;
    unsigned activeSides = 0;
    int restingLeft = -1, restingRight = -1;
    int stoppedLeft = -1, stoppedRight = -1;
    ready_workout::Selection captured;
    ready_stall::WorkingSet stall;
    uint32_t lastFreshMs = 0;
    ready_set_report::MonitorWindow readWindow;
    bool shortReadPending = false, usedShortRetry = false;
    uint32_t retryWarmup = 0, retryWorking = 0;
    bool journalMarked = false;
    unsigned stopAttempts = 0;
    uint32_t lastStopMs = 0;
    int deckForceL = -1, deckForceR = -1; // hundredths of a kg, measured before pickup
    int windowL = 0, windowR = 0;
    uint32_t forceWindowAt = 0;
    bool measuringDeckForce = false;
    uint32_t dockStartedMs = 0, lastClearAttemptMs = 0;
    bool journalWriteFailed = false, repeatAcknowledgedStop = false;
    bool attemptedMonitorLookup = false;
    uint32_t monitorLookupMs = 0;
    bool settlingAtDock = false;
    uint8_t failStreak = 0;   // RC31: consecutive monitor reads without a fresh, valid frame.
    bool pickupTensionSeen = false;
    bool gapNoted = false;
    // RC32: the steady cable force where the handles actually rest while idle.
    // A pulley, bar or retractor hanging on the cables raises it above the
    // bare-deck force, so stops and pickups compare against this instead.
    int restRefL = -1, restRefR = -1;
    int restWinL = 0, restWinR = 0;
    uint32_t restWinAt = 0;
    bool restWin = false;
    // RC32: steady-force fallback after an acknowledged stop.
    int stopWinL = 0, stopWinR = 0;
    uint32_t stopWinAt = 0;
    bool stopWin = false;
    // RC32: last values the stop check compared, for the stuck snapshot.
    int checkLeft = -1, checkRight = -1, limitLeft = -1, limitRight = -1;
    int lastForceL = -1, lastForceR = -1;
    bool lastSlow = false;
    uint8_t settledHow = 0;   // ready_set_history::Settled
};

// RC31 timing, from Phoenix BleConstants (HEARTBEAT_READ_TIMEOUT_MS,
// MAX_CONSECUTIVE_TIMEOUTS, MONITOR_LOSS_WINDOW_MS).
constexpr uint8_t activeLossReads = 5;
constexpr uint32_t activeLossMs = 7500;
constexpr uint32_t weakSignalMs = 3000;      // Show "Weak Bluetooth signal" during a set.
constexpr uint32_t referenceHoldMs = 5000;   // Keep a learned start height through this long an outage.
constexpr uint32_t countdownHoldMs = 1500;   // Phoenix's per-read deadline.
// Connection interval 11.25 to 15 ms with no peripheral latency: what Phoenix
// asks Android for (CONNECTION_PRIORITY_HIGH). NimBLE's default is 30 to 50 ms.
constexpr uint16_t connIntervalMin = 9, connIntervalMax = 12, connLatency = 0, connTimeout = 500;

inline void receiveDiagnostic(uint32_t epoch, const uint8_t* data, size_t length) {
    ready_fault::Temperatures temps;
    if (ready_fault::readTemperatures(data, length, temps)) {
        portENTER_CRITICAL(&repLock);
        if (connectionEpoch == epoch) { liveTemps = temps; liveTempsAt = nowMs(); }
        portEXIT_CRITICAL(&repLock);
    }
    ready_fault::Record report;
    if (!ready_fault::readFault(data, length, report)) return;
    portENTER_CRITICAL(&repLock);
    if (countable && connectionEpoch == epoch && pairView.connectedTrainer[0]) {
        ready_pairing::copyName(report.trainer, pairView.connectedTrainer);
        if (!report.matches(lastFault)) {
            lastFault = report;
            faultRevision.fetch_add(1);
        }
    }
    portEXIT_CRITICAL(&repLock);
}

// GATT reads can block. Discover once per connection and do optional reads
// on idle only, after the control/stop path. If a trainer exposes notifications,
// the callback also captures faults during a set without adding active reads.
inline void sampleDiagnostic(NimBLEClient& client, CountConnection& count, uint32_t now) {
    if (!count.diagnosticLookup) {
        count.diagnosticLookup = true;
        auto* service = client.getService(uartService);
        static const NimBLEUUID uuid(ready_fault::characteristic);
        count.diagnostic = service ? service->getCharacteristic(uuid) : nullptr;
        auto* ch = count.diagnostic;
        if (ch && (ch->canNotify() || ch->canIndicate())) {
            const uint32_t epoch = count.epoch;
            count.diagnosticSubscribed = ch->subscribe(ch->canNotify(),
                [epoch](NimBLERemoteCharacteristic*, uint8_t* bytes, size_t length, bool) {
                    receiveDiagnostic(epoch, bytes, length);
                }, true);
        }
    }
    auto* ch = count.diagnostic;
    if (!ch || !ch->canRead() || !client.isConnected()) return;
    // RC35: keep reading while idle (every 5 s when notifications are on) so the
    // temperatures on Machine diagnostics stay current.
    if (count.diagnosticRead && now - count.diagnosticReadAt < (count.diagnosticSubscribed ? 5000u : 2000u)) return;
    count.diagnosticRead = true;
    count.diagnosticReadAt = now;
    const auto frame = ch->readValue();
    if (client.isConnected()) receiveDiagnostic(count.epoch, frame.data(), frame.size());
}

// Storage is worker-owned. BLE callbacks only replace a small in-memory record.
inline void persistDiagnostic(uint32_t now) {
    if (!journalReady || savedFaultRevision == faultRevision.load() ||
        (faultWriteFailed && now - faultWriteAt < 5000)) return;
    portENTER_CRITICAL(&repLock);
    const auto snapshot = lastFault;
    const uint32_t revision = faultRevision.load();
    portEXIT_CRITICAL(&repLock);
    char record[ready_fault::storageSize];
    ready_fault::encode(snapshot, record);
    faultWriteAt = now;
    faultWriteFailed = journal.putString(ready_fault::storageKey, record) != std::strlen(record);
    if (!faultWriteFailed) savedFaultRevision = revision;
}

inline void subscribeReps(NimBLEClient& client, CountConnection& count) {
    const TickType_t now = xTaskGetTickCount();
    if (count.subscribed || (count.subscribeAttempts && now - count.lastSubscribeAttempt < pdMS_TO_TICKS(3000))) return;
    ++count.subscribeAttempts;
    count.lastSubscribeAttempt = now;
    auto* service = client.getService(uartService);
    auto* rx = service ? service->getCharacteristic(uartRx) : nullptr;
    count.canWriteWorkout = rx && rx->canWrite();
    auto* rep = service ? service->getCharacteristic(repsUuid) : nullptr;
    if (rep && (rep->canNotify() || rep->canIndicate())) {
        const uint32_t epoch = count.epoch;
        count.subscribed = rep->subscribe(rep->canNotify(),
            [epoch](NimBLERemoteCharacteristic*, uint8_t* bytes, size_t n, bool) {
                receiveTrainerCounts(epoch, bytes, n);
            }, true);
    }
}

inline void readCableTest(CountConnection& count, const NimBLEAttValue& frame, uint32_t revision, uint32_t now) {
    if (count.revision != revision) {
        count.revision = revision;
        count.motion.reset();
        count.setupStartedMs = now;
    }
    const uint32_t elapsed = now - count.setupStartedMs;
    const auto seconds = elapsed < cableTestSeconds * 1000 ? (cableTestSeconds * 1000 - elapsed + 999) / 1000 : 0;
    auto state = ready_reps::Status::Waiting;
    if (!ready_motion::Counter::validFrame(frame.data(), frame.size())) {
        state = ready_reps::Status::Unavailable;
    } else if (!seconds) {
        count.motion.sample(frame.data(), frame.size(), now);
        if (now - count.motion.lastSampleMs() > ready_motion::Counter::maxGapMs)
            state = ready_reps::Status::Unavailable;
        else if (count.motion.readyToCount())
            state = ready_reps::Status::Receiving;
    }
    const uint32_t completed = count.motion.completed();
    portENTER_CRITICAL(&repLock);
    if (countRevision == revision && reps.source == Source::Motion) {
        reps.setupSeconds = seconds;
        reps.status = state;
        reps.warmup = completed < 3 ? completed : 3;
        reps.working = completed - reps.warmup;
    }
    portEXIT_CRITICAL(&repLock);
}

inline void findMonitor(NimBLEClient& client, CountConnection& count) {
    if (count.monitor) return;
    const uint32_t now = nowMs();
    if (count.attemptedMonitorLookup && now - count.monitorLookupMs < 1000) return;
    count.monitorLookupMs = now;
    count.attemptedMonitorLookup = true;
    auto* service = client.getService(uartService);
    count.monitor = service ? service->getCharacteristic(monitorUuid) : nullptr;
}

constexpr uint32_t stoppedGapMs = 1500;     // RC33
constexpr uint32_t voiceStartHoldMs = 1500; // RC33
constexpr int restingForceTolerance = 25;  // All forces below are hundredths of a kilogram.
constexpr int observedDeckForce = 250;      // Both cables in the owner's resting monitor captures.

// Start a new window when the parked readings change appreciably. An early
// zero sample or handling transient cannot permanently lower the reference.
inline void observeRestingForce(CountConnection& count, const NimBLEAttValue& frame,
                                bool lost, bool fresh, uint32_t now) {
    const bool valid = !lost && frame.size() == 26;
    if (valid && !fresh) return;
    if (valid && !count.pickup.docked()) {
        count.measuringDeckForce = false;
        return;
    }
    const int left = valid ? ready_reps::u16le(frame.data() + 8) : -1;
    const int right = valid ? ready_reps::u16le(frame.data() + 14) : -1;
    if (!valid || left > 300 || right > 300) {
        count.measuringDeckForce = false;
        count.deckForceL = count.deckForceR = -1;
        return;
    }
    if (count.deckForceL >= 0 &&
        (std::abs(left - count.deckForceL) > restingForceTolerance ||
         std::abs(right - count.deckForceR) > restingForceTolerance))
        count.deckForceL = count.deckForceR = -1;
    if (!count.measuringDeckForce || std::abs(left - count.windowL) > restingForceTolerance ||
        std::abs(right - count.windowR) > restingForceTolerance) {
        count.measuringDeckForce = true;
        count.windowL = left;
        count.windowR = right;
        count.forceWindowAt = now;
    } else if (now - count.forceWindowAt >= 320) {
        count.deckForceL = (count.windowL + left) / 2;
        count.deckForceR = (count.windowR + right) / 2;
        count.windowL = left;
        count.windowR = right;
        count.forceWindowAt = now;
    }
}

constexpr int restLearnCeiling = 1500;    // RC32: 15 kg; anything heavier is not hardware at rest.
constexpr int stoppedForceLeeway = 100;   // RC32: 1 kg above where the cables rested before the set.
constexpr uint32_t restLearnMs = 1000;
constexpr uint32_t stopSteadyMs = 3000;

// RC32: learn the idle resting force from any quiet, steady second. In Idle the
// trainer applies no workout load, so a steady force here is the hardware on
// the cables (bar, pulley, retractor), not resistance.
inline void observeIdleRest(CountConnection& count, const uint8_t* frame, bool valid, bool fresh,
                            bool slow, uint32_t now) {
    if (!valid || !fresh) return;
    const int left = ready_reps::u16le(frame + 8), right = ready_reps::u16le(frame + 14);
    if (!slow || left > restLearnCeiling || right > restLearnCeiling) {
        count.restWin = false;
        return;
    }
    if (!count.restWin || std::abs(left - count.restWinL) > restingForceTolerance ||
        std::abs(right - count.restWinR) > restingForceTolerance) {
        count.restWin = true;
        count.restWinL = left;
        count.restWinR = right;
        count.restWinAt = now;
    } else if (now - count.restWinAt >= restLearnMs) {
        count.restRefL = (count.restWinL + left) / 2;
        count.restRefR = (count.restWinR + right) / 2;
        count.restWinL = left;
        count.restWinR = right;
        count.restWinAt = now;
    }
}

inline int restLimitLeft(const CountConnection& count) {
    const int deck = count.deckForceL >= 0 && count.deckForceR >= 0 ? count.deckForceL : observedDeckForce;
    return count.restRefL > deck ? count.restRefL : deck;
}
inline int restLimitRight(const CountConnection& count) {
    const int deck = count.deckForceL >= 0 && count.deckForceR >= 0 ? count.deckForceR : observedDeckForce;
    return count.restRefR > deck ? count.restRefR : deck;
}

inline bool restingTension(const uint8_t* frame, const CountConnection& count,
                           int leeway = restingForceTolerance) {
    const int left = ready_reps::u16le(frame + 8), right = ready_reps::u16le(frame + 14);
    return left <= restLimitLeft(count) + leeway && right <= restLimitRight(count) + leeway;
}

// A clean same-connection stop can clear at a new exercise height. After an
// uncertain start/write/disconnect, only verified native deck clearance counts.
inline bool observeStoppedPosition(NimBLEClient& client, CountConnection& count, bool clean,
                                   ready_reps::DeckStatus& status) {
    using ready_reps::DeckStatus;
    findMonitor(client, count);
    NimBLEAttValue frame;
    if (count.monitor && count.monitor->canRead()) frame = count.monitor->readValue();
    if (!client.isConnected()) return false;
    const uint32_t now = nowMs();
    const bool valid = ready_motion::Counter::validFrame(frame.data(), frame.size());
    count.pickup.sample(frame.data(), frame.size(), now);
    // RC33: one late reading after a stop no longer restarts the settle check;
    // only 1.5 s without a fresh reading does (RC32 used 750 ms).
    if (!valid || (!count.pickup.fresh() && now - count.lastFreshMs > stoppedGapMs)) {
        count.stoppedPose = {};
        count.settlingAtDock = false;
        status = DeckStatus::Telemetry;
        return false;
    }
    if (!count.pickup.fresh()) return false;
    count.lastFreshMs = now;
    if (!count.pickup.continuous()) {
        count.stoppedPose = {};
        count.settlingAtDock = false;
    }
    const int leftForce = ready_reps::u16le(frame.data() + 8);
    const int rightForce = ready_reps::u16le(frame.data() + 14);
    // RC32: the trainer has acknowledged the stop. Compare against where these
    // cables rested before the set, plus 1 kg, instead of a fixed bare-deck
    // force. A pulley or retractor keeps the cables loaded after every stop.
    const int limitL = restLimitLeft(count) + stoppedForceLeeway;
    const int limitR = restLimitRight(count) + stoppedForceLeeway;
    count.checkLeft = count.lastForceL = leftForce;
    count.checkRight = count.lastForceR = rightForce;
    count.limitLeft = limitL;
    count.limitRight = limitR;
    const bool slowNow = ready_workout::slowCables(frame.data());
    // Fallback for a stop with no idle reference yet: three seconds of quiet
    // cables at an unchanging force below 15 kg and below half the set weight
    // means nobody is pulling against resistance. Echo has no fixed weight, so
    // it relies on the learned limit alone.
    const int halfSet = count.captured.mode == ready_modes::kEcho ? 0 :
        static_cast<int>(count.captured.targetLb * 45.359237 / 2);
    const int steadyCeiling = halfSet < restLearnCeiling ? halfSet : restLearnCeiling;
    bool steadyForce = false;
    if (!slowNow || leftForce > steadyCeiling || rightForce > steadyCeiling) {
        count.stopWin = false;
    } else if (!count.stopWin || std::abs(leftForce - count.stopWinL) > restingForceTolerance ||
               std::abs(rightForce - count.stopWinR) > restingForceTolerance) {
        count.stopWin = true;
        count.stopWinL = leftForce;
        count.stopWinR = rightForce;
        count.stopWinAt = now;
    } else {
        steadyForce = now - count.stopWinAt >= stopSteadyMs;
    }
    const bool belowLimit = leftForce <= limitL && rightForce <= limitR;
    if (!belowLimit && !steadyForce) {
        count.stoppedPose = {};
        count.settlingAtDock = false;
        status = ready_reps::u16le(frame.data() + 8) > 10000 || ready_reps::u16le(frame.data() + 14) > 10000 ?
                 DeckStatus::Telemetry : DeckStatus::Tension;
        return false;
    }
    count.stoppedLeft = leftForce;
    count.stoppedRight = rightForce;
    count.settledHow = static_cast<uint8_t>(belowLimit ? ready_set_history::Settled::BelowLimit :
                                                         ready_set_history::Settled::SteadyForce);
    const bool slow = ready_workout::slowCables(frame.data());
    if (clean) {
        status = DeckStatus::Position;
        if (slow) {
            const bool distinctDeck = count.pickup.nearDockOrigin() &&
                (count.nativeDeparture || count.relative.separateFromDeck());
            return count.stoppedPose.observe(count.pickup.position(), now, distinctDeck ? 400 : 1000);
        }
        count.stoppedPose = {};
        return false;
    }
    const bool physicalDeck = count.pickup.docked() && count.pickup.nearDockOrigin();
    status = physicalDeck ? DeckStatus::Waiting : DeckStatus::ReturnHandles;
    if (!physicalDeck || !slow) {
        count.settlingAtDock = false;
        return false;
    }
    if (!count.settlingAtDock) {
        count.settlingAtDock = true;
        count.dockStartedMs = now;
    }
    count.settledHow = static_cast<uint8_t>(ready_set_history::Settled::Deck);
    return now - count.dockStartedMs >= 400;
}

// RC32: what the dial is waiting on right now, and the numbers it is checking.
// When the same waiting message stays up for 10 s, keep a copy for the report.
inline void watchStuck(const CountConnection& count, uint32_t now) {
    using namespace ready_set_history;
    static const char* shown = nullptr;
    static uint32_t since = 0;
    static bool saved = false;
    portENTER_CRITICAL(&repLock);
    const char* message = nullptr;
    int limitL = -1, limitR = -1;
    if (reps.phase == Phase::StopSent) {
        message = ready_reps::deckHint(reps.deckStatus);
        limitL = count.limitLeft;
        limitR = count.limitRight;
    } else if (reps.phase == Phase::StopUnknown) {
        message = "Stop not confirmed by trainer";
    } else if (reps.phase == Phase::Countdown && reps.setupSeconds == 0) {
        message = "Countdown waiting for a steady hold";
        limitL = restLimitLeft(count) + restingForceTolerance;
        limitR = restLimitRight(count) + restingForceTolerance;
    } else if (reps.phase == Phase::Idle && pickupEnabled && !reps.armed) {
        message = reps.pickupBlocker ? reps.pickupBlocker : readyDetail;
        limitL = restLimitLeft(count) + restingForceTolerance;
        limitR = restLimitRight(count) + restingForceTolerance;
    }
    if (message != shown) {
        // The episode ended; record how long the saved one stayed up.
        if (saved && history.stuckCount) {
            history.stuck[history.stuckHead].shownMs = now - since;
            ++historyRevision;
        }
        shown = message;
        since = now;
        saved = false;
    }
    Stuck s;
    s.setNumber = setReports.latest.number;
    s.uptimeS = now / 1000;
    s.shownMs = message ? now - since : 0;
    if (message) std::snprintf(s.message, sizeof(s.message), "%s", message);
    s.phase = static_cast<uint8_t>(reps.phase);
    s.deckStatus = static_cast<uint8_t>(reps.deckStatus);
    s.slow = count.lastSlow;
    s.forceL = clamp16(count.lastForceL);
    s.forceR = clamp16(count.lastForceR);
    s.limitL = clamp16(limitL);
    s.limitR = clamp16(limitR);
    s.restRefL = clamp16(count.restRefL);
    s.restRefR = clamp16(count.restRefR);
    s.deckL = clamp16(count.deckForceL);
    s.deckR = clamp16(count.deckForceR);
    const auto pos = count.pickup.position();
    s.posL = clamp16(pos.leftMm);
    s.posR = clamp16(pos.rightMm);
    s.parkKnown = count.relative.known();
    if (s.parkKnown) {
        s.parkL = clamp16(count.relative.park().leftMm);
        s.parkR = clamp16(count.relative.park().rightMm);
    }
    liveCheck = s;
    if (message && !saved && now - since >= stuckAfterMs) {
        saved = true;
        history.stuckHead = history.stuckCount ? (history.stuckHead + 1) % kStuck : 0;
        if (history.stuckCount < kStuck) ++history.stuckCount;
        uint32_t newest = 0;
        for (const auto& old : history.stuck) if (old.number > newest) newest = old.number;
        s.number = newest + 1;
        history.stuck[history.stuckHead] = s;
        ++historyRevision;
    }
    portEXIT_CRITICAL(&repLock);
}

// RC32: written only from Idle or after the stop, never during a set.
inline void persistHistory() {
    if (!historyReady) return;
    static ready_set_history::Saved copy;  // Off the worker's stack.
    const uint32_t now = nowMs();
    portENTER_CRITICAL(&repLock);
    const bool between = reps.phase == Phase::Idle || reps.phase == Phase::StopSent ||
                         reps.phase == Phase::StartFailed;
    const uint32_t revision = historyRevision;
    const bool write = historyLoaded && between && revision != savedHistoryRevision &&
                       now - historyWriteAt >= (historyWriteFailed ? 5000u : 2000u);
    if (write) copy = history;
    portEXIT_CRITICAL(&repLock);
    if (!write) return;
    const bool ok = historyStore.putBytes(ready_set_history::storageKey, &copy, sizeof(copy)) == sizeof(copy);
    portENTER_CRITICAL(&repLock);
    historyWriteAt = now;
    historyWriteFailed = !ok;
    if (ok) savedHistoryRevision = revision;
    portEXIT_CRITICAL(&repLock);
}

inline void loadHistory() {
    if (historyLoaded) return;
    static ready_set_history::Saved restored;
    const bool opened = historyStore.begin(ready_set_history::storageName, false);
    bool usable = opened;
    bool present = false;
    if (opened && historyStore.isKey(ready_set_history::storageKey)) {
        present = true;
        usable = historyStore.getBytesLength(ready_set_history::storageKey) == sizeof(restored) &&
                 historyStore.getBytes(ready_set_history::storageKey, &restored, sizeof(restored)) == sizeof(restored) &&
                 restored.valid();
    }
    portENTER_CRITICAL(&repLock);
    if (present && usable) history = restored;
    historyReady = opened;
    historyReadError = opened && present && !usable;
    historyLoaded = true;
    portEXIT_CRITICAL(&repLock);
}

inline bool serviceStop(NimBLEClient& client, CountConnection& count) {
    const uint32_t now = nowMs();
    portENTER_CRITICAL(&repLock);
    if (reps.phase == Phase::StopUnknown && count.stopAttempts < 3 && now - count.lastStopMs >= 1000)
        setPhaseLocked(Phase::Stopping);
    if (resetStopBudget) {
        count.stopAttempts = 0;
        resetStopBudget = false;
    }
    const Phase phase = reps.phase;
    auto deck = reps.deckStatus;
    const bool clean = cleanEnd;
    portEXIT_CRITICAL(&repLock);
    if (phase == Phase::Stopping || count.repeatAcknowledgedStop) {
        count.repeatAcknowledgedStop = false;
        ++count.stopAttempts;
        const bool accepted = ready_old_school::stop(client) && client.isConnected();
        count.lastStopMs = nowMs();
        count.settlingAtDock = false;
        count.stoppedPose = {};
        count.stopWin = false;
        portENTER_CRITICAL(&repLock);
        if (!accepted) cleanEnd = false;
        if (auto* h = historyEntryLocked())
            if (accepted && h->stopAckMs == ready_set_history::none) h->stopAckMs = historyClockLocked();
        if (reportOpen) {
            auto& r = setReports.latest;
            if (r.attempts < UINT8_MAX) ++r.attempts;
            r.stop = accepted ? ReportWrite::Acknowledged : ReportWrite::Unconfirmed;
            if (!accepted) r.flags |= ready_set_report::MissedStopAck;
            if (!cleanEnd) r.flags |= ready_set_report::DeckRequired;
            markReportChangedLocked();
        }
        setPhaseLocked(accepted ? Phase::StopSent : Phase::StopUnknown);
        if (accepted) {
            if (!cleanEnd && reps.ended) {
                const Cause cause = reportOpen ? setReports.latest.cause : Cause::None;
                switch (cause) {
                case Cause::InvalidReading: case Cause::TimedOut: case Cause::Discontinuity:
                    reps.interruptedReason = "Cable readings interrupted";
                    break;
                case Cause::Disconnected:
                    reps.interruptedReason = "Connection interrupted";
                    break;
                default:
                    reps.interruptedReason = "Stop needed verification";
                }
            }
            reps.deckStatus = ready_reps::DeckStatus::Waiting;
            if (reps.ended && !finishPublished) {
                pendingFinish = reps;
                finishPublished = true;
            }
        }
        portEXIT_CRITICAL(&repLock);
        return true;
    }
    if (phase != Phase::StopSent) return phase == Phase::StopUnknown;
    const bool settled = observeStoppedPosition(client, count, clean, deck);
    if (!client.isConnected()) return true;
    const bool retryDue = !count.journalWriteFailed || now - count.lastClearAttemptMs >= 1000;
    portENTER_CRITICAL(&repLock);
    const bool stillStopped = reps.phase == Phase::StopSent;
    const bool clear = stillStopped && clean == cleanEnd && settled && retryDue && !pendingFinish.ended;
    if (stillStopped)
        reps.deckStatus = settled && count.journalWriteFailed ? ready_reps::DeckStatus::Storage : deck;
    clearingJournal = clear;
    portEXIT_CRITICAL(&repLock);
    if (clear) {
        count.lastClearAttemptMs = nowMs();
        const bool committed = journalReady && journal.putBool("unresolved", false);
        count.journalWriteFailed = !committed;
        if (committed) {
            count.pose = {};
            count.relative.relearn();
            count.deckForceL = count.deckForceR = -1;
            // RC32: after an acknowledged stop, the quiet force the cables
            // settled at is the hardware at rest. Start the next pickup from it.
            if (count.stoppedLeft >= 0 && count.stoppedRight >= 0 &&
                count.stoppedLeft <= restLearnCeiling && count.stoppedRight <= restLearnCeiling) {
                count.restRefL = count.stoppedLeft;
                count.restRefR = count.stoppedRight;
            }
            count.journalMarked = false;
            count.measuringDeckForce = false;
        }
        portENTER_CRITICAL(&repLock);
        if (committed) {
            if (auto* h = historyEntryLocked()) {
                using ready_set_history::clamp16;
                h->clearedMs = historyClockLocked();
                h->settledBy = count.settledHow;
                h->stopForceL = clamp16(count.checkLeft);
                h->stopForceR = clamp16(count.checkRight);
                h->stopLimitL = clamp16(count.limitLeft);
                h->stopLimitR = clamp16(count.limitRight);
                ++historyRevision;
            }
            noteReportFlagLocked(ready_set_report::Cleared);
            recoveryPending = false;
            const bool reuseRest = cleanEnd && pickupEnabled && count.preparedGeneration == setupGeneration &&
                                   nowMs() - count.lastFreshMs <= ready_motion::Counter::maxGapMs;
            cleanEnd = false;
            publishConfigLocked();
            idleLocked();
            if (reuseRest) {
                // Credit only time and force actually observed on uninterrupted Ready.
                count.restingLeft = count.stoppedLeft;
                count.restingRight = count.stoppedRight;
                if (count.stoppedPose.observe(count.pickup.position(), count.lastFreshMs))
                    count.relative.adoptRest(count.pickup.position(), count.pickup.position(), count.pickup.timestamp(), count.lastFreshMs);
                else
                    count.relative.resumeLearning(count.stoppedPose);
                count.preparedGeneration = setupGeneration;
            }
        } else {
            reps.deckStatus = ready_reps::DeckStatus::Storage;
        }
        clearingJournal = false;
        portEXIT_CRITICAL(&repLock);
    }
    return true;
}

// Called with repLock held. These strings are serial diagnostics for a real
// board on which a missing capability would otherwise just look like waiting.
inline const char* idleBlocker(const CountConnection& count, uint16_t mtu, bool telemetryOk) {
    if (reps.bootStopPending) return "Previous stop pending. Connect trainer to clear";
    if (pairView.busy && pairLoaded) return "Bluetooth settings in progress";
    if (!selection.valid()) return "Check mode and workout settings on Ready";
    if (!journalReady) return "Workout recovery storage unavailable";
    if (selection.mode == ready_modes::kEcho) {
        if (mtu < 35) return "Bluetooth MTU below 35 bytes for Echo";
    } else if (mtu < 99) return "Bluetooth MTU below 99 bytes";
    if (!count.canWriteWorkout) return "Workout RX missing acknowledged write";
    if (!count.subscribed) return "Waiting for trainer rep subscription";
    if (!telemetryOk) return "Waiting for fresh cable position data";
    if (!pickupEnabled) return "Return to the Ready screen";
    if (voiceStartEnabled && !voiceAvailable) return "Voice Start unavailable";
    return nullptr;
}

// Only an isolated slow host read can preserve an idle reference. RC28
// recorded one 883 ms read, 80 ms between polls, and a 240 ms trainer advance.
// A trainer-side gap, host scheduling pause, or run of repeated packets still
// follows ordinary learning. These bounds do not apply after pickup.
inline bool isolatedLateRead(uint32_t age, const ready_set_report::GapTiming& timing) {
    return age > ready_motion::Counter::maxGapMs && age <= 1200 &&
           timing.trainerAdvanceMs > 0 && timing.trainerAdvanceMs <= 400 &&
           timing.duplicates == 0 && timing.insideReadsMs == timing.finalReadMs &&
           timing.finalReadMs <= age && age - timing.finalReadMs <= 200;
}

// Use exactly the active-set synchronous monitor read for both paths. The
// worker's normal 80 ms delay still separates successive reads.
inline uint32_t readMonitor(CountConnection& count, NimBLEAttValue& frame) {
    if (!count.monitor || !count.monitor->canRead()) return ready_set_report::unknown;
    const uint32_t started = nowMs();
    frame = count.monitor->readValue();
    return nowMs() - started;
}

inline bool serviceBench(NimBLEClient& client, CountConnection& count, uint32_t revision) {
    using ready_bench::State;
    portENTER_CRITICAL(&repLock);
    const unsigned window = bench.current;
    if (!window) {
        portEXIT_CRITICAL(&repLock);
        return false;
    }
    if (nowMs() - bench.lastActivity >= ready_bench::lockTimeoutMs) {
        closeBenchLocked("Benchmark lock expired", nowMs());
        portEXIT_CRITICAL(&repLock);
        return true;
    }
    auto& sample = bench.windows[window - 1];
    const bool running = sample.state == State::Running && revision == countRevision;
    const bool first = !sample.timing;
    portEXIT_CRITICAL(&repLock);
    if (!running) return true; // Keep pickup blocked between windows and until the Mac closes.

    if (first) {
        findMonitor(client, count);
        const bool readable = count.monitor && count.monitor->canRead();
        // RSSI may issue a synchronous controller query. Take all metadata
        // before opening the measurement window.
        const auto info = client.getConnInfo();
        const int rssi = client.getRssi();
        const auto mtu = client.getMTU();
        portENTER_CRITICAL(&repLock);
        if (bench.current != window || revision != countRevision) {
            portEXIT_CRITICAL(&repLock);
            return true;
        }
        sample.interval = info.getConnInterval();
        sample.latency = info.getConnLatency();
        sample.rssi = rssi;
        sample.mtu = mtu;
        if (!readable) sample.interrupt("Monitor characteristic unavailable", nowMs());
        else {
            sample.timing = true;
            sample.started = nowMs();
        }
        portEXIT_CRITICAL(&repLock);
        if (!readable || !client.isConnected()) return true;
    }

    NimBLEAttValue frame;
    const uint32_t readMs = readMonitor(count, frame);
    const uint32_t now = nowMs();
    const bool connected = client.isConnected();
    vitruvian::CablePositions pos{};
    const bool valid = ready_motion::Counter::validFrame(frame.data(), frame.size()) &&
                       vitruvian::decodeCablePositions(frame.data(), frame.size(), pos);
    const bool parked = valid && pos.leftMm > -50 && pos.leftMm < 50 && pos.rightMm > -50 && pos.rightMm < 50 &&
                        ready_workout::slowCables(frame.data()) && restingTension(frame.data(), count);
    portENTER_CRITICAL(&repLock);
    if (bench.current == window && revision == countRevision && sample.state == State::Running) {
        bench.lastActivity = now;
        if (readMs == ready_set_report::unknown) sample.interrupt("Monitor characteristic unavailable", now);
        else {
            sample.observe(now, readMs, valid, valid ? ready_reps::u32le(frame.data()) : 0, ready_motion::Counter::maxGapMs);
            if (!connected) sample.interrupt("Trainer disconnected", now);
            else if (valid && !parked) sample.interrupt("Rest both handles on the deck", now);
            else if (sample.elapsed >= ready_bench::durationMs) {
                if (sample.fresh < 2) sample.interrupt("Insufficient fresh monitor readings", now);
                else sample.state = State::Complete;
            }
        }
    }
    portEXIT_CRITICAL(&repLock);
    return true;
}

inline void processCount(NimBLEClient& client, CountConnection& count,
                         Source source, uint32_t revision) {
    if (serviceStop(client, count)) return;
    if (serviceBench(client, count, revision)) return;
    subscribeReps(client, count);
    findMonitor(client, count);
    portENTER_CRITICAL(&repLock);
    const uint32_t workingBeforeRead = reps.working;
    const uint32_t warmupBeforeRead = reps.warmup;
    portEXIT_CRITICAL(&repLock);
    NimBLEAttValue frame;
    // Count validated notifications independently of credited reps and the USB trace.
    const uint32_t beforeRead = validRepNotifications.load(std::memory_order_relaxed);
    const uint32_t readMs = readMonitor(count, frame);
    const uint32_t notifications = validRepNotifications.load(std::memory_order_relaxed) - beforeRead;
    if (!client.isConnected()) return;
    const uint32_t now = nowMs();
    const bool valid = ready_motion::Counter::validFrame(frame.data(), frame.size());
    const uint32_t previousStamp = count.pickup.timestamp();
    count.pickup.sample(frame.data(), frame.size(), now);
    const bool fresh = count.pickup.fresh();
    const auto timing = count.readWindow.observe(now, count.lastFreshMs, previousStamp, valid,
        valid ? ready_reps::u32le(frame.data()) : 0, fresh, readMs);
    // Repeating frames between new samples can be normal. Never issue a start
    // from one; an interrupted stream invalidates the pending start or set.
    const bool lost = !valid || (fresh && !count.pickup.continuous()) ||
                      (!fresh && now - count.lastFreshMs > ready_motion::Counter::maxGapMs);
    const uint32_t priorAge = now - count.lastFreshMs;
    if (valid && fresh) {
        count.lastForceL = ready_reps::u16le(frame.data() + 8);
        count.lastForceR = ready_reps::u16le(frame.data() + 14);
        count.lastSlow = ready_workout::slowCables(frame.data());
    }
    ready_perf::noteRead(readMs == ready_set_report::unknown ? UINT32_MAX : readMs, valid, fresh,
                         fresh && count.lastFreshMs ? priorAge : 0);
    // RC31: like Phoenix's MetricPollingEngine, a late, repeated or failed read
    // is ridden out. Only a run of failures that also spans activeLossMs ends a set.
    if (valid && fresh) count.failStreak = 0;
    else if (count.failStreak < 255) ++count.failStreak;
    const bool linkLost = count.failStreak >= activeLossReads && priorAge >= activeLossMs;
    // A fresh reading after a gap is a resynchronisation, not a fault.
    const bool resync = valid && fresh && !count.pickup.continuous();
    if (fresh) count.lastFreshMs = now;
    const bool deload = fresh && count.stall.observeDeload(now, frame.data(), count.pickup.continuous());
    const uint16_t mtu = client.getMTU();
    portENTER_CRITICAL(&repLock);
    if (!countable || connectionEpoch != count.epoch || revision != countRevision) {
        portEXIT_CRITICAL(&repLock);
        return;
    }
    source = reps.source;
    if (reps.phase != Phase::Idle || source != Source::Idle) {
        count.confirmingPark = false;
        count.lastIdleQuietAtPark = false;
    }
    if (source == Source::Motion) {
        portEXIT_CRITICAL(&repLock);
        readCableTest(count, frame, revision, now);
        return;
    }
    if (reps.phase == Phase::Idle) {
        using Stage = ready_relative::Pickup::Stage;
        using Prompt = ready_reps::PickupPrompt;
        using Voice = ready_reps::VoicePrompt;
        const char* setupBlocker = idleBlocker(count, mtu, true);
        // RC31: a late or repeated reading pauses pickup. It no longer discards
        // the learned start height; only a long outage does.
        if (!(valid && fresh) && !setupBlocker && count.relative.known() && !count.confirmingPark &&
            count.preparedGeneration == setupGeneration && priorAge < referenceHoldMs) {
            portEXIT_CRITICAL(&repLock);
            return;
        }
        const bool idleLost = lost && !(valid && fresh);
        const char* blocker = idleLost ? idleBlocker(count, mtu, false) : setupBlocker;
        const bool eligible = !blocker;
        const auto pos = count.pickup.position();
        const bool slow = valid && ready_workout::slowCables(frame.data());
        observeRestingForce(count, frame, lost, fresh, now);
        // Never learn while an earlier stop is unresolved: the trainer may still be loaded.
        if (!reps.bootStopPending && !recoveryPending)
            observeIdleRest(count, frame.data(), valid, fresh, slow, now);
        const bool low = valid && restingTension(frame.data(), count);
        // RC31: once the start height is known, a tension change while you lift
        // is part of the pickup. Phoenix's detector never uses force. Tension is
        // checked once, when the start command is about to be sent.
        const bool known = count.relative.known();
        const bool wasQuietAtPark = count.lastIdleQuietAtPark;
        count.lastIdleQuietAtPark = false;
        const bool quietMotionSetup = !setupBlocker && !voiceStartEnabled && fresh && slow && low &&
            count.preparedGeneration == setupGeneration && count.restingLeft >= 0 && count.restingRight >= 0 &&
            std::abs(int(ready_reps::u16le(frame.data() + 8)) - count.restingLeft) <= restingForceTolerance &&
            std::abs(int(ready_reps::u16le(frame.data() + 14)) - count.restingRight) <= restingForceTolerance;
        if (count.confirmingPark && (!quietMotionSetup || lost ||
            !ready_workout::samePose(pos, count.parkToConfirm))) {
            // The original reference and its pending motion were discarded on
            // entry. Record the one lost reference, then learn the actual height.
            const auto reason = !valid ? PickupReason::Invalid : lost && fresh ? PickupReason::Discontinuous :
                lost ? PickupReason::Timeout : !low ? PickupReason::Tension : PickupReason::CheckFailed;
            const auto travel = fresh ? vitruvian::CablePositions{
                std::abs(pos.leftMm - count.parkToConfirm.leftMm), std::abs(pos.rightMm - count.parkToConfirm.rightMm)} :
                vitruvian::CablePositions{-1, -1};
            notePickupLocked(PickupStage::Ready, PickupStage::Learning, reason, true, travel);
            count.confirmingPark = false;
        }
        if (!count.confirmingPark && wasQuietAtPark && reps.armed && count.motionPickupTracked &&
            quietMotionSetup && count.relative.stage() == Stage::Resting && ready_workout::samePose(count.relative.park(), pos) &&
            idleLost && isolatedLateRead(priorAge, timing)) {
            count.parkToConfirm = count.relative.park();
            count.confirmingPark = true;
            count.parkConfirmation = {};
            count.relative.relearn();
            count.pose = {};
            count.motionPickupTracked = false;
            clearVoiceLocked();
        }
        if (count.confirmingPark) {
            // Never count the delayed sample as confirmation. Confirmation
            // requires distinct subsequent samples spanning a quiet 200 ms.
            const bool confirmed = !lost && count.parkConfirmation.observe(pos, now, 200);
            if (confirmed) {
                count.relative.adoptRest(count.parkToConfirm, pos, count.pickup.timestamp(), now);
                count.confirmingPark = false;
                count.lastIdleQuietAtPark = count.motionPickupTracked = true;
                notePickupLocked(PickupStage::Ready, PickupStage::Ready, PickupReason::Reconfirmed, false,
                                 count.relative.extensionFromPark(pos, 3));
            }
            reps.armed = confirmed;
            reps.pickupPrompt = confirmed ? Prompt::Move : Prompt::None;
            reps.pickupBlocker = confirmed ? nullptr : "Checking start height";
            readyDetail = confirmed ? ready_reps::pickupHint(Prompt::Move) : reps.pickupBlocker;
            portEXIT_CRITICAL(&repLock);
            return;
        }
        const bool tensionReset = !low && (!known || voiceStartEnabled);
        if (count.preparedGeneration != setupGeneration || !eligible || idleLost || tensionReset) {
            if (count.motionPickupTracked && count.relative.known() && !voiceStartEnabled &&
                count.preparedGeneration == setupGeneration && pickupEnabled && (idleLost || (eligible && tensionReset))) {
                const auto reason = !idleLost ? PickupReason::Tension : !valid ? PickupReason::Invalid :
                                    fresh ? PickupReason::Discontinuous : PickupReason::Timeout;
                const vitruvian::CablePositions travel = valid && fresh ? count.relative.extensionFromPark(pos, 3) :
                    vitruvian::CablePositions{-1, -1};
                notePickupLocked(ready_pickup_report::stageOf(count.relative.stage()),
                                 PickupStage::Learning, reason, true, travel);
            }
            count.motionPickupTracked = false;
            // No workout was dispatched on a cancelled countdown. Discard its
            // pickup and learn a fresh, quiet reference wherever the handles are.
            count.relative.relearn();
            count.pose = {};
            count.preparedGeneration = setupGeneration;
            if (reps.voicePrompt == Voice::Speak) clearVoiceLocked();
        }
        bool steady = false, moved = false;
        if (eligible && fresh && valid && (low || (known && !voiceStartEnabled))) {
            // Placing handles on an unambiguously separate native deck can't
            // initiate a set. Let that quiet deck become the next reference.
            if (count.relative.atSeparateDeck(pos, count.pickup.nearDockOrigin())) {
                if (count.motionPickupTracked && !voiceStartEnabled)
                    notePickupLocked(ready_pickup_report::stageOf(count.relative.stage()), PickupStage::Learning,
                                     PickupReason::Deck, true, count.relative.extensionFromPark(pos, 3));
                count.relative.relearn();
            }
            const auto beforePickup = count.relative.stage();
            steady = count.relative.observe(pos, slow, now);
            moved = count.relative.earlyPickup(pos, frame.data(), now);
            const auto afterPickup = count.relative.stage();
            // RC31: remember whether this pickup saw raised tension, so the
            // countdown's quiet hold restarts and must itself be at rest tension.
            if (afterPickup != Stage::Moved) count.pickupTensionSeen = !low;
            else if (!low) count.pickupTensionSeen = true;
            count.motionPickupTracked = !voiceStartEnabled && count.relative.known();
            if (count.motionPickupTracked && beforePickup != afterPickup) {
                const bool returnedToStart = beforePickup == Stage::Moved && afterPickup == Stage::Resting;
                const auto reason = returnedToStart ? PickupReason::Returned :
                                    afterPickup == Stage::Moved ? PickupReason::Moved : PickupReason::Learned;
                notePickupLocked(ready_pickup_report::stageOf(beforePickup), ready_pickup_report::stageOf(afterPickup),
                                 reason, returnedToStart, count.relative.extensionFromPark(pos, 3));
            }
            if (count.relative.stage() == Stage::Resting && slow && low && count.relative.atPark(pos)) {
                count.lastIdleQuietAtPark = !voiceStartEnabled;
                count.restingLeft = ready_reps::u16le(frame.data() + 8);
                count.restingRight = ready_reps::u16le(frame.data() + 14);
            }
        }
        bool voiceStable = false;
        if (voiceStartEnabled && fresh) {
            // A trained phrase supplies intent. Both cables must be quiet and
            // unloaded, with at least one clear of the ambiguous native origin.
            if (eligible && low && slow && !count.pickup.nearDockOrigin())
                voiceStable = count.pose.observe(pos, now);
            else count.pose = {};
            if (voiceStable && reps.voicePrompt != Voice::Speak) {
                clearVoiceLocked();
                reps.voicePrompt = Voice::Speak;
            } else if (!voiceStable && reps.voicePrompt == Voice::Speak) {
                clearVoiceLocked();
            }
        }
        // RC33: a spoken Start survives one late reading (RC32 dropped it after 750 ms).
        if (voiceStartPending && now - voiceRequestAt > voiceStartHoldMs)
            voiceStartPending = false;
        const bool spokenStart = voiceStartPending && reps.voicePrompt == Voice::Speak && voiceStable;
        if (voiceStartEnabled ? spokenStart : (moved || steady)) {
            reps.spokenStart = spokenStart;
            count.voiceAnchor = pos;
            cleanEnd = false;
            startWriteIssued = false;
            count.captured = selection;
            setMode = selection.mode;
            autoEndSent = false;
            if (usbTraceEnabled) {
                const uint32_t next = usbTrace.set + 1;
                usbTrace = {};
                usbTrace.set = next;
                usbTrace.requested = count.captured;
            }
            count.nativeDeparture = count.relative.departsNativeDeck(pos);
            // Keep the learned resting reference and any sides that moved on
            // pickup. A start from that same pose discovers sides on the first rep.
            if (!spokenStart)
                count.pose = steady && !count.pickupTensionSeen ? count.relative.settledPose() : ready_workout::StartingPose{};
            count.pickupTensionSeen = false;
            count.deckReturn = {};
            count.activeSides = count.relative.departureSides() | count.relative.participatingSides(pos);
            count.journalMarked = false;
            count.shortReadPending = false;
            count.usedShortRetry = false;
            count.stopAttempts = 0;
            count.setupStartedMs = now;
            if (slow && low) count.pose.observe(pos, now);
            if (!spokenStart)
                notePickupLocked(ready_pickup_report::stageOf(count.relative.stage()), PickupStage::Countdown,
                                 moved ? PickupReason::Fast : PickupReason::Hold, false,
                                 count.relative.extensionFromPark(pos, 3));
            count.motionPickupTracked = false;
            setPhaseLocked(Phase::Countdown);
            reps.warmupTarget = ready_workout::calibrationReps;
            reps.review = {};
            reps.review.mode = count.captured.mode;
            reps.review.targetLb = count.captured.targetLb;
            reps.setupSeconds = count.captured.countdownEnabled ? count.captured.seconds : 0;
        } else {
            const Stage stage = count.relative.stage();
            const bool tensionOk = low || (count.relative.known() && !voiceStartEnabled);
            reps.armed = eligible && tensionOk && stage == Stage::Resting;
            if (voiceStartEnabled && reps.voicePrompt != Voice::Speak)
                reps.voicePrompt = !voiceAvailable ? Voice::Unavailable : reps.armed ? Voice::Pickup : Voice::None;
            reps.pickupBlocker = blocker ? blocker : !tensionOk ? "Waiting for resting cable tension" : nullptr;
            if (!reps.pickupBlocker && voiceStartEnabled && reps.voicePrompt != Voice::Speak)
                reps.pickupBlocker = count.pickup.nearDockOrigin() ? "Extend a cable for voice start" : "Hold steady for voice start";
            reps.pickupPrompt = reps.pickupBlocker ? Prompt::None :
                stage == Stage::Resting ? Prompt::Move : stage == Stage::Moved ? Prompt::Settle : Prompt::Waiting;
            readyDetail = reps.voicePrompt == Voice::Speak ? ready_reps::voiceStartHint :
                          reps.pickupBlocker ? reps.pickupBlocker : ready_reps::pickupHint(reps.pickupPrompt);
        }
        portEXIT_CRITICAL(&repLock);
        return;
    }
    if (reps.phase == Phase::Active) {
        // RC31: the trainer keeps running its own program through a Bluetooth
        // gap, so a late, repeated or failed read is not a reason to stop.
        // Hold the screen, note a weak signal, and stop only when the link is
        // really gone (activeLossReads failures spanning activeLossMs), or on
        // a disconnect, which the connection loop handles.
        if (!(valid && fresh)) {
            if (linkLost) {
                recordEndLocked(!valid ? Cause::InvalidReading : Cause::TimedOut,
                                true, priorAge, frame.size(), timing,
                                readMs == ready_set_report::unknown ? ready_set_report::unknown : notifications);
                cleanEnd = false;
                setPhaseLocked(Phase::Stopping);
            } else if (priorAge > ready_motion::Counter::maxGapMs) {
                if (!count.gapNoted) {
                    count.gapNoted = true;
                    ready_perf::noteToleratedGap();
                    if (reportOpen && !valid && setReports.latest.shortReadsSkipped < UINT8_MAX)
                        ++setReports.latest.shortReadsSkipped;
                    loadTracker.gap();
                    reps.load = loadTracker.view();
                    loadPublishedMs = now;
                }
                reps.weakSignal = priorAge >= weakSignalMs;
            }
            portEXIT_CRITICAL(&repLock);
            serviceStop(client, count);
            return;
        }
        count.gapNoted = false;
        reps.weakSignal = false;
        if (resync) {
            // Load windows and the rerack hold never span a gap.
            loadTracker.gap();
            count.deckReturn = {};
        }
        if (reps.phase == Phase::Active) {
            const int mode = count.captured.mode;
            if (usbTraceEnabled && usbTrace.set && frame.size() == 26) {
                usbTrace.haveMonitor = true;
                usbTrace.monitorAt = now;
                usbTrace.pos = count.pickup.position();
                usbTrace.leftCentiKg = ready_reps::u16le(frame.data() + 8);
                usbTrace.rightCentiKg = ready_reps::u16le(frame.data() + 14);
            }
            const bool repDuringRead = workingBeforeRead != reps.working || warmupBeforeRead != reps.warmup;
            const bool working = reps.working > 0 || (reps.warmupTarget && reps.warmup >= reps.warmupTarget);
            const double target = mode == ready_modes::kEcho ? 0 : count.captured.targetLb;
            // A rep notification can arrive while GATT is reading a force
            // sample. Its side of that boundary is ambiguous.
            count.activeSides |= count.relative.participatingSides(count.pickup.position());
            const unsigned contributing = count.activeSides;
            if (repDuringRead)
                loadTracker.gap();
            else
                loadTracker.observe(frame.data(), frame.size(), contributing, working, target);
            const auto loadView = loadTracker.view();
            // RC33: range of motion, short reps, loading, slowing and balance.
            if (!repDuringRead && frame.size() == 26) {
                const auto p = count.pickup.position();
                const auto signedAt = [&](int offset) {
                    const int raw = int(frame.data()[offset]) + 256 * int(frame.data()[offset + 1]);
                    return raw >= 32768 ? raw - 65536 : raw;
                };
                const bool calibrated = reps.working > 0 || (reps.warmupTarget && reps.warmup >= reps.warmupTarget);
                insight.observe(p.leftMm, p.rightMm, signedAt(6), signedAt(12),
                                int(ready_reps::u16le(frame.data() + 8)), int(ready_reps::u16le(frame.data() + 14)),
                                contributing, calibrated, trainerTops, reps.working, target, now,
                                ready_reps::u16le(frame.data() + 16));
                // RC34: publish with the load tick, so the arc, bars and load
                // share one frame, and only when something visibly moved.
                // Flags still publish at once. RC33 drew 10 extra frames a second.
                const auto& iv = insight.view();
                const auto& was = reps.insight;
                const auto apart = [](int a, int b, int step) { return a < 0 || b < 0 ? a != b : std::abs(a - b) >= step; };
                const bool flags = iv.shortRep != was.shortRep || iv.slowing != was.slowing ||
                                   iv.ramping != was.ramping || iv.shortReps != was.shortReps;
                const bool moved = apart(iv.romPermille, was.romPermille, 25) || iv.tickPermille != was.tickPermille ||
                                   apart(iv.leftBar, was.leftBar, 5) || apart(iv.rightBar, was.rightBar, 5);
                const bool loadTick = now - loadPublishedMs >= loadPublishMs;
                if (flags || (moved && loadTick && now - insightPublishedMs >= 2 * loadPublishMs)) {
                    reps.insight = iv;
                    insightPublishedMs = now;
                }
                // RC34: Speed auto-end (Phoenix: two reps in a row at 20 percent loss).
                // The loss is known shortly after the top; with Stop at top on, the
                // rep showing grey there is credited and the stop goes at once.
                if (iv.slowStreak >= ready_insight::autoEndStreak && !autoEndSent &&
                    speedAutoEnd.load(std::memory_order_relaxed)) {
                    autoEndSent = true;
                    reps.insight = iv;
                    if (reps.pendingRep && stopAtTopReps.load(std::memory_order_relaxed) > 0 && stopAtTopAllowed())
                        creditTopRepLocked();
                    cancelOrStopLocked(true, Cause::SpeedLoss);
                }
            }
            if (reps.review.hasTarget() || mode == ready_modes::kEcho)
                reps.review.sample(loadView);
            // Events publish at once; the moving number at a steady 10 per second.
            if (now - loadPublishedMs >= loadPublishMs || loadView.targetReached != reps.load.targetReached ||
                loadView.lastRep != reps.load.lastRep) {
                reps.load = loadView;
                loadPublishedMs = now;
            }
            lastLoadMs = now;
            const auto position = count.pickup.position();
            const auto extension = count.relative.extensionFromPark(position, contributing);
            // A signed or near-zero exercise position can be away from the
            // learned rest. Treat native zero as another deck only when distinct.
            count.nativeDeparture |= count.relative.departsNativeDeck(position);
            const bool deck = count.pickup.nearDockOrigin() &&
                              (count.nativeDeparture || count.relative.separateFromDeck());
            // The validated physical rerack can end even a calibration set.
            // Do not classify an ambiguous signed exercise height as the deck.
            bool reracked = false;
            if (deck && ready_workout::slowCables(frame.data()))
                reracked = count.deckReturn.observe(position, now, 2500);
            else count.deckReturn = {};
            const auto end = count.stall.observeEnd(now, frame.data(), position, deck,
                reps, repDuringRead, mode == ready_modes::kEcho, deload, count.captured.stallSeconds,
                &extension, count.relative.atPark(position), restingTension(frame.data(), count),
                count.restingLeft, count.restingRight);
            if (reracked || end != ready_stall::End::None) {
                reps.stallStopped = end == ready_stall::End::TimedStall;
                const auto trigger = reracked ? Cause::Rerack : reps.stallStopped ? Cause::TimedStall :
                    end == ready_stall::End::NativeDeload ? Cause::Deload : Cause::ReturnedToRest;
                recordEndLocked(trigger, false, priorAge, frame.size());
                cleanEnd = true;
                setPhaseLocked(Phase::Stopping);
            }
        }
        portEXIT_CRITICAL(&repLock);
        serviceStop(client, count);
        return;
    }
    if (reps.phase != Phase::Countdown && reps.phase != Phase::Starting) {
        portEXIT_CRITICAL(&repLock);
        serviceStop(client, count);
        return;
    }
    const auto position = count.pickup.position();
    if (fresh) count.nativeDeparture |= count.relative.departsNativeDeck(position);
    const bool movingStart = fresh && !ready_workout::slowCables(frame.data());
    // RC31: during the countdown a tension change only restarts the quiet
    // hold (motion start); the start command still requires resting tension.
    const bool tensionHigh = valid && fresh && !restingTension(frame.data(), count);
    const bool lostRaisedPose = fresh && ((reps.spokenStart && tensionHigh) ||
        (reps.spokenStart && (movingStart || count.pickup.nearDockOrigin() ||
                              !ready_workout::samePose(count.voiceAnchor, position))));
    const bool returned = fresh && !reps.spokenStart && (count.relative.atPark(position) ||
        count.relative.atSeparateDeck(position, count.pickup.nearDockOrigin()));
    // A short gap or a resynchronising reading restarts the hold instead of cancelling.
    const bool countdownLost = !(valid && fresh) ? priorAge > countdownHoldMs : false;
    if (resync || (tensionHigh && !reps.spokenStart)) count.pose = {};
    if (countdownLost || lostRaisedPose || returned) {
        const auto cause = !countdownLost ? Cause::StartPoseLost :
            !valid ? Cause::InvalidReading : Cause::TimedOut;
        const auto pickupCause = countdownLost ? (!valid ? PickupReason::Invalid : PickupReason::Timeout) :
                                 lostRaisedPose ? PickupReason::Tension :
                                 count.relative.atPark(position) ? PickupReason::Returned : PickupReason::Deck;
        const auto travel = valid && fresh && count.relative.known() ? count.relative.extensionFromPark(position, 3) :
                            vitruvian::CablePositions{-1, -1};
        cancelOrStopLocked(false, cause, priorAge, frame.size(), pickupCause, travel);
        count.pickup.reset();
        portEXIT_CRITICAL(&repLock);
        serviceStop(client, count);
        return;
    }
    if (!(valid && fresh)) {
        portEXIT_CRITICAL(&repLock);
        return;
    }
    // The countdown can run during pickup. Its expiry alone never
    // authorizes a command; verify a full quiet hold at the final position.
    bool steady = false;
    if (movingStart || tensionHigh || resync) count.pose = {};
    else steady = count.pose.observe(position, now, reps.spokenStart ? 1000 : ready_workout::motionSettleMs);
    const uint32_t elapsed = now - count.setupStartedMs;
    const uint32_t duration = count.captured.countdownEnabled ? count.captured.seconds * 1000 : 0;
    if (reps.phase == Phase::Countdown) {
        reps.setupSeconds = elapsed < duration ? (duration - elapsed + 999) / 1000 : 0;
        if (elapsed < duration || !steady) {
            portEXIT_CRITICAL(&repLock);
            return;
        }
        if (!reps.spokenStart)
            notePickupLocked(PickupStage::Countdown, PickupStage::Starting, PickupReason::Hold, false,
                             count.relative.extensionFromPark(position, 3));
        setPhaseLocked(Phase::Starting);
        beginReportLocked(count.captured, count.setupStartedMs);
        if (auto* h = historyEntryLocked()) {
            using ready_set_history::clamp16;
            if (count.relative.known()) {
                h->parkL = clamp16(count.relative.park().leftMm);
                h->parkR = clamp16(count.relative.park().rightMm);
            }
            h->startL = clamp16(position.leftMm);
            h->startR = clamp16(position.rightMm);
            h->startForceL = clamp16(ready_reps::u16le(frame.data() + 8));
            h->startForceR = clamp16(ready_reps::u16le(frame.data() + 14));
            h->restRefL = clamp16(restLimitLeft(count));
            h->restRefR = clamp16(restLimitRight(count));
        }
    }
    portEXIT_CRITICAL(&repLock);
    if (!count.journalMarked) {
        persistSetReport(true);
        // Returning to the worker loop after the flash commit ensures that the
        // final gate sees a new hold sample, even if flash was slow.
        // Commit the owner before arming the recovery flag. A power loss between
        // these writes cannot leave an unresolved set without its identity.
        const char* owner = pairConfig.name;
        const bool ownerSaved = ready_pairing::validName(owner) &&
            (journal.getString("load-owner", "") == owner || journal.putString("load-owner", owner) == std::strlen(owner));
        count.journalMarked = ownerSaved && journal.putBool("unresolved", true) != 0;
        if (!count.journalMarked) {
            portENTER_CRITICAL(&repLock);
            recordEndLocked(Cause::StorageFailed, false);
            setPhaseLocked(Phase::StartFailed);
            portEXIT_CRITICAL(&repLock);
        }
        return;
    }
    if (!steady) return;
    portENTER_CRITICAL(&repLock);
    const bool canSend = reps.phase == Phase::Starting && pickupEnabled;
    if (canSend) {
        startWriteIssued = true;
        trainer.beginPickup();
    }
    const auto observeWrite = usbTraceEnabled ? traceActivation : nullptr;
    portEXIT_CRITICAL(&repLock);
    if (!canSend) { serviceStop(client, count); return; }
    const auto& workout = count.captured;
    const bool sent = workout.mode == ready_modes::kEcho
        ? ready_echo::start(client, workout.echoLevel, workout.eccentricPercent, observeWrite)
        : ready_old_school::start(client, workout.mode, workout.targetLb, workout.progressionKg, observeWrite);
    const bool started = sent && client.isConnected();
    portENTER_CRITICAL(&repLock);
    if (auto* h = historyEntryLocked())
        if (started) h->startAckMs = historyClockLocked();
    if (reportOpen) {
        setReports.latest.start = started ? ReportWrite::Acknowledged : ReportWrite::Unconfirmed;
        if (reps.phase == Phase::Starting && !started) recordEndLocked(Cause::StartUnconfirmed, true);
    }
    if (usbTraceEnabled && usbTrace.set)
        usbTrace.write = sent ? ready_set_trace::Write::Acknowledged : ready_set_trace::Write::Unconfirmed;
    // Cancellation can arrive while GATT is waiting for the write response.
    // Unknown or failed writes are reconciled by RESET, never retried as starts.
    if (!started) {
        reps.warmup = 0;
        reps.working = 0;
    }
    if (reps.phase == Phase::Starting) {
        if (started) {
            count.stall.begin(nowMs(), count.pickup.position());
            count.failStreak = 0;
            count.gapNoted = false;
            ready_perf::beginSet(nowMs());
        }
        setPhaseLocked(started ? Phase::Active : Phase::Stopping);
    }
    portEXIT_CRITICAL(&repLock);
    serviceStop(client, count);
}

struct LedSelection {
    uint32_t revision = 0; // Zero until the user chooses a scheme.
    std::array<uint32_t, 3> colors{};
    float brightness = 0.0f;
    bool cycle = false;  // RGB / Tiamat: keep stepping through the presets.
};

static portMUX_TYPE ledLock = portMUX_INITIALIZER_UNLOCKED;
static LedSelection selected;
static ReadyLedStatus ledStatus = ReadyLedStatus::Unset;

// Phoenix BlePacketFactory.createColorScheme: LE 0x11, 8 reserved bytes,
// LE float brightness, and the three RGB stops twice in the same order.
inline std::array<uint8_t, 34> makeLedFrame(const LedSelection& choice) {
    std::array<uint8_t, 34> frame{};
    frame[0] = 0x11;
    uint32_t bits;
    static_assert(sizeof(bits) == sizeof(choice.brightness), "32-bit brightness required");
    std::memcpy(&bits, &choice.brightness, sizeof(bits));
    for (size_t i = 0; i < 4; ++i) frame[12 + i] = static_cast<uint8_t>(bits >> (8 * i));
    size_t offset = 16;
    for (int copy = 0; copy < 2; ++copy) {
        for (const uint32_t rgb : choice.colors) {
            frame[offset++] = static_cast<uint8_t>(rgb >> 16);
            frame[offset++] = static_cast<uint8_t>(rgb >> 8);
            frame[offset++] = static_cast<uint8_t>(rgb);
        }
    }
    return frame;
}

inline bool sendLed(NimBLEClient& client, const LedSelection& choice, bool preferUnacknowledged = false) {
    const auto frame = makeLedFrame(choice);
    // A small MTU can cause a long-write fallback which truncates on some
    // peripherals. Send the complete lighting command in one ATT write.
    if (client.getMTU() < static_cast<uint16_t>(frame.size() + 3)) return false;
    NimBLERemoteService* service = client.getService(uartService);
    auto* rx = service ? service->getCharacteristic(uartRx) : nullptr;
    if (!rx || (!rx->canWrite() && !rx->canWriteNoResponse())) return false;
    const bool acknowledged = rx->canWrite() && !(preferUnacknowledged && rx->canWriteNoResponse());
    return rx->writeValue(frame.data(), frame.size(), acknowledged);
}

inline String journalOwner() {
    if (journal.isKey("load-owner")) return journal.getString("load-owner", "");
    // Only the original single-trainer firmware could create an ownerless journal.
    return journal.isKey("pair-v1") ? String("") : String(ready_pairing::legacyTrainer);
}

inline bool hasLegacyReadyPrefs() {
    Preferences previous;
    if (!previous.begin("ready-dial", true)) return false;
    constexpr const char* legacyKeys[] = {
        "load-verified", "target-lb", "mode-state", "set-options", "show-comp",
        "led-scheme", "start-delay", "quick-steps", "review-options"
    };
    bool found = false;
    for (const auto key : legacyKeys) {
        if (previous.isKey(key)) { found = true; break; }
    }
    previous.end();
    return found;
}

inline bool loadPairConfig() {
    loadPickupReport();
    if (!faultStoreLoaded && journalReady) {
        faultStoreLoaded = true;
        ready_fault::Record restored;
        const auto saved = journal.getString(ready_fault::storageKey, "");
        if (ready_fault::restore(saved.c_str(), restored)) {
            portENTER_CRITICAL(&repLock);
            lastFault = restored;
            savedFaultRevision = faultRevision.fetch_add(1) + 1;
            portEXIT_CRITICAL(&repLock);
        }
    }
    if (journal.isKey("pair-v1")) {
        const auto saved = journal.getString("pair-v1", "");
        if (!ready_pairing::decodeConfig(saved.c_str(), pairConfig)) {
            pairConfig.name[0] = 0;
            pairConfig.manualHold = true;
        }
    } else if (journal.isKey("unresolved") || hasLegacyReadyPrefs()) {
        pairConfig = {};  // Migrate the single trainer used by RC2.
    } else {
        // Record first installation before anyone changes a Ready preference.
        // Subsequent boots must continue to require an explicit trainer choice.
        pairConfig.name[0] = 0;
        if (journal.putString("pair-v1", "10:") != 3) {
            portENTER_CRITICAL(&repLock);
            pairView.message = "Cannot save Bluetooth setup";
            portEXIT_CRITICAL(&repLock);
            return false;
        }
    }
    const bool unresolved = journalReady && journal.getBool("unresolved", false);
    loadSetReports(unresolved);
    if (unresolved) {
        // RC2 could only load the original trainer and had no owner key.
        const auto owner = journalOwner();
        ready_pairing::copyName(pairConfig.name, ready_pairing::validName(owner.c_str()) ? owner.c_str() : "");
    }
    portENTER_CRITICAL(&repLock);
    recoveryPending = reps.bootStopPending = unresolved;
    pairView.busy = false;
    pairLoaded = true;
    pairView.message = !journalReady ? "Recovery storage unavailable" :
        unresolved ? "Reconnect to previous trainer" : !pairConfig.name[0] ? "Choose a trainer" : "";
    publishConfigLocked();
    portEXIT_CRITICAL(&repLock);
    return true;
}

inline bool compatible(const NimBLEAdvertisedDevice* device) {
    if (!device || !device->isAdvertisingService(uartService)) return false;
    const auto name = device->getName();
    return name.size() == std::strlen(name.c_str()) && ready_pairing::validName(name.c_str());
}

inline void scanForPicker(NimBLEScan& scan) {
    ready_pairing::View found;
    const auto results = scan.getResults(4500);
    for (int i = 0; i < results.getCount() && found.count < ready_pairing::maxDevices; ++i) {
        const auto* device = results.getDevice(i);
        if (!compatible(device)) continue;
        const auto name = device->getName();
        bool exists = false;
        for (int j = 0; j < found.count; ++j)
            if (name == found.devices[j]) exists = true;
        if (!exists) ready_pairing::copyName(found.devices[found.count++], name.c_str());
    }
    scan.clearResults();
    portENTER_CRITICAL(&repLock);
    std::memcpy(pairView.devices, found.devices, sizeof(found.devices));
    pairView.count = found.count;
    pairView.message = found.count ? "Choose a trainer" : "No trainers found";
    portEXIT_CRITICAL(&repLock);
}

inline bool pairCommandPending() {
    portENTER_CRITICAL(&repLock);
    const bool waiting = pairRequest.action != ready_pairing::Action::None;
    portEXIT_CRITICAL(&repLock);
    return waiting;
}

// A request can arrive during a scan or an attempt to connect. Before issuing
// any workout commands the worker processes that request and rechecks identity.
inline void processPairRequest(NimBLEScan& scan, NimBLEClient& client) {
    using ready_pairing::Action;
    portENTER_CRITICAL(&repLock);
    const auto request = pairRequest;
    pairRequest = {};
    portEXIT_CRITICAL(&repLock);
    if (request.action == Action::None) return;
    if (request.action == Action::Search) {
        scanForPicker(scan);
    } else {
        auto next = pairConfig;
        switch (request.action) {
        case Action::Select:
            ready_pairing::copyName(next.name, request.name);
            next.manualHold = false;
            break;
        case Action::Connect: next.manualHold = false; break;
        case Action::Disconnect: next.manualHold = true; break;
        case Action::AutoConnect: next.automatic = request.enabled; break;
        case Action::Forget: next.name[0] = 0; next.manualHold = true; break;
        default: break;
        }
        char encoded[ready_pairing::nameSize + 3];
        ready_pairing::encodeConfig(next, encoded);
        const bool changed = std::strcmp(next.name, pairConfig.name) ||
            next.manualHold != pairConfig.manualHold || next.automatic != pairConfig.automatic;
        const bool saved = journalReady && (!changed || journal.putString("pair-v1", encoded) == std::strlen(encoded));
        if (saved) {
            if (request.action == Action::Disconnect || request.action == Action::Forget ||
                (request.action == Action::Select && std::strcmp(next.name, pairConfig.name))) {
                // Keep the previous session unusable until the host reports the
                // actual disconnect. Repeating the call also covers a transient failure.
                while (client.isConnected()) {
                    client.disconnect();
                    vTaskDelay(pdMS_TO_TICKS(80));
                }
            }
            pairConfig = next;
            if (request.action != Action::AutoConnect || !next.automatic) {
                manualConnect = (request.action == Action::Connect || request.action == Action::Select) &&
                                !client.isConnected();
            }
        }
        const bool stillConnected = client.isConnected();
        portENTER_CRITICAL(&repLock);
        if (!stillConnected) pairView.connectedTrainer[0] = 0;
        publishConfigLocked();
        pairView.message = !saved ? "Could not save Bluetooth change" :
            request.action == Action::Forget ? "Trainer forgotten" :
            request.action == Action::Disconnect ? "Disconnected" :
            request.action == Action::AutoConnect ? "Auto-connect saved" : "Trainer selected";
        portEXIT_CRITICAL(&repLock);
    }
    portENTER_CRITICAL(&repLock);
    pairView.busy = pairView.searching = false;
    portEXIT_CRITICAL(&repLock);
}

inline void handleConnected(NimBLEClient& client, NimBLEScan* scan = nullptr) {
    if (!journalReady) journalReady = journal.begin("knob-workout", false);
    const bool recover = journalReady && journal.getBool("unresolved", false);
    if (recover && (!ready_pairing::validName(pairConfig.name) || !(journalOwner() == pairConfig.name))) {
        // Do not send even a stop to another trainer.
        client.disconnect();
        return;
    }
    portENTER_CRITICAL(&repLock);
    const uint32_t epoch = ++connectionEpoch;
    trainer.resetConnection();
    cleanEnd = false;
    const bool repeatStop = recover && reps.phase == Phase::StopSent;
    if (!repeatStop && (recover || reps.bootStopPending || reps.phase == Phase::StopUnknown)) {
        reps.bootStopPending = false;
        setPhaseLocked(Phase::Stopping);
    } else if (!repeatStop) {
        idleLocked();
    }
    countable = true;
    ready_pairing::copyName(pairView.connectedTrainer, pairConfig.name);
    pairView.message = recover ? "Finishing previous stop" : "Trainer connected";
    publishConfigLocked();
    portEXIT_CRITICAL(&repLock);
    status.store(ReadyLinkStatus::Connected);
    // RC31: ask for a short connection interval so each monitor read takes one
    // short connection event instead of a 50 ms one.
    client.updateConnParams(connIntervalMin, connIntervalMax, connLatency, connTimeout);
    vTaskDelay(pdMS_TO_TICKS(200));
    if (client.isConnected()) {
        const auto info = client.getConnInfo();
        ready_perf::noteConnection(info.getConnInterval(), info.getConnLatency(), client.getRssi());
    }
    CountConnection count(epoch);
    count.repeatAcknowledgedStop = repeatStop;
    uint32_t activeRevision = 0;
    unsigned attempts = 0;
    TickType_t lastAttempt = 0;
    led_presets::Cycle ledCycle;
    bool ledCycling = false;  // Only after the chosen colour itself was accepted.
    while (client.isConnected()) {
        if (scan && pairCommandPending()) {
            processPairRequest(*scan, client);
            if (!client.isConnected()) break;
            count.pickup.reset();
            count.lastFreshMs = 0;
        }
        portENTER_CRITICAL(&repLock);
        const auto source = reps.source;
        const uint32_t revision = countRevision;
        portEXIT_CRITICAL(&repLock);
        processCount(client, count, source, revision);
        portENTER_CRITICAL(&repLock);
        const bool allowLed = !bench.current && reps.phase == Phase::Idle && (!pairLoaded || !pairView.busy);
        portEXIT_CRITICAL(&repLock);
        portENTER_CRITICAL(&ledLock);
        const LedSelection snapshot = selected;
        portEXIT_CRITICAL(&ledLock);
        const TickType_t now = xTaskGetTickCount();
        if (snapshot.revision != activeRevision) {
            activeRevision = snapshot.revision;
            attempts = 0;
            ledCycling = false;
        }
        if (allowLed && activeRevision && attempts < 3 &&
            (attempts == 0 || now - lastAttempt >= pdMS_TO_TICKS(1500))) {
            ++attempts;
            lastAttempt = now;
            const bool success = sendLed(client, snapshot);
            if (success || attempts == 3) {
                portENTER_CRITICAL(&ledLock);
                if (selected.revision == activeRevision) {
                    ledStatus = success ? ReadyLedStatus::Sent : ReadyLedStatus::Failed;
                }
                portEXIT_CRITICAL(&ledLock);
                attempts = 3;
                ledCycling = success && snapshot.cycle;
                ledCycle.restart(nowMs());
            }
        }
        // V1.1: RGB / Tiamat. Never while a set is starting, running or stopping,
        // and it pauses as soon as the cables leave their resting place, so no
        // light command sits between a cable reading and the start of a set.
        // The trainer keeps the last colour until the cables are at rest again.
        const bool cablesQuiet = count.relative.stage() != ready_relative::Pickup::Stage::Moved && !count.confirmingPark;
        if (ledCycling && client.isConnected() && ledCycle.due(nowMs(), allowLed && cablesQuiet)) {
            const auto& next = ledCycle.scheme();
            LedSelection frame;
            frame.colors = {next.rgb[0], next.rgb[1], next.rgb[2]};
            frame.brightness = next.brightness;
            const bool success = sendLed(client, frame, true);
            ledCycle.sent(nowMs(), success);
            if (ledCycle.stopped()) {
                portENTER_CRITICAL(&ledLock);
                if (selected.revision == activeRevision) ledStatus = ReadyLedStatus::Failed;
                portEXIT_CRITICAL(&ledLock);
            }
        }
        if (allowLed && client.isConnected()) sampleDiagnostic(client, count, nowMs());
        portENTER_CRITICAL(&repLock);
        const Phase phaseNow = reps.phase;
        const bool sampling = pickupEnabled || phaseNow != Phase::Idle || reps.source != Source::Idle || bench.current;
        portEXIT_CRITICAL(&repLock);
        // RC31: flash writes pause both CPU cores' caches. Keep them out of an
        // active set; the reports are written as soon as the set ends.
        watchStuck(count, nowMs());
        // RC33: sample signal strength once a second (a local controller query).
        static uint32_t lastRssiMs = 0;
        if (nowMs() - lastRssiMs >= 1000 && client.isConnected()) {
            lastRssiMs = nowMs();
            ready_perf::noteRssi(client.getRssi());
        }
        if (phaseNow != Phase::Active) {
            persistSetReport();
            schedulePickupReport();
            persistDiagnostic(nowMs());
            persistHistory();
        }
        // RC31: Phoenix starts the next monitor read as soon as the last one
        // returns. Do the same whenever cable data matters; the read itself
        // paces the loop. Menus and Bluetooth settings keep the slow 80 ms rate.
        vTaskDelay(pdMS_TO_TICKS(sampling ? 1 : 80));
    }
    portENTER_CRITICAL(&repLock);
    closeBenchLocked("Trainer disconnected", nowMs());
    countable = false;
    cleanEnd = false;
    if ((reps.phase == Phase::Countdown && !reps.spokenStart) ||
        (reps.phase == Phase::Idle && count.confirmingPark) ||
        (reps.phase == Phase::Idle && count.motionPickupTracked && pickupEnabled && !voiceStartEnabled &&
         count.relative.stage() == ready_relative::Pickup::Stage::Moved)) {
        const auto from = reps.phase == Phase::Countdown ? PickupStage::Countdown :
                          count.confirmingPark ? PickupStage::Ready : ready_pickup_report::stageOf(count.relative.stage());
        notePickupLocked(from, PickupStage::Learning, PickupReason::Disconnected, true);
    }
    if (reportOpen && (reps.phase == Phase::Starting || reps.phase == Phase::Active ||
                       reps.phase == Phase::Stopping || reps.phase == Phase::StopUnknown || reps.phase == Phase::StopSent)) {
        recordEndLocked(Cause::Disconnected, true, nowMs() - count.lastFreshMs);
        noteReportFlagLocked(ready_set_report::LostConnection | ready_set_report::DeckRequired);
    }
    pairView.connectedTrainer[0] = 0;
    if (reps.phase == Phase::StopSent) {
        recoveryPending = true;
        reps.deckStatus = ready_reps::DeckStatus::Telemetry;
    } else if (reps.phase == Phase::Starting || reps.phase == Phase::Active ||
               reps.phase == Phase::Stopping || reps.phase == Phase::StopUnknown) {
        recoveryPending = true;
        setPhaseLocked(Phase::StopUnknown);
    } else {
        idleLocked();
    }
    publishConfigLocked();
    portEXIT_CRITICAL(&repLock);
    persistSetReport();
    schedulePickupReport();
    portENTER_CRITICAL(&ledLock);
    if (selected.revision) ledStatus = ReadyLedStatus::Pending;
    portEXIT_CRITICAL(&ledLock);
}

inline bool findAndConnect(NimBLEScan& scan, NimBLEClient& client) {
    const NimBLEScanResults results = scan.getResults(6000);
    const NimBLEAdvertisedDevice* match = nullptr;
    for (int i = 0; i < results.getCount(); ++i) {
        const auto* device = results.getDevice(i);
        if (compatible(device) && device->getName() == pairConfig.name) {
            if (match) return false;  // An ambiguous identifier must not receive a workout or RESET.
            match = device;
        }
    }
    if (!match || pairCommandPending()) return false;
    status.store(ReadyLinkStatus::Connecting);
    return client.connect(match);
}

inline void run(void*) {
    // Leave Home usable while the trainer is offline. handleConnected() moves
    // straight to the stop handshake before any pickup, monitor read or LED write.
    loadPickupReport();
    loadHistory();
    while (!(journalReady = journal.begin("knob-workout", false))) {
        portENTER_CRITICAL(&repLock);
        setupStoreUnavailable = true;
        pairView.message = "Recovery storage unavailable";
        portEXIT_CRITICAL(&repLock);
        status.store(ReadyLinkStatus::Unavailable);
        xSemaphoreTake(wake, pdMS_TO_TICKS(5000));
    }
    while (!loadPairConfig()) {
        portENTER_CRITICAL(&repLock);
        setupStoreUnavailable = true;
        portEXIT_CRITICAL(&repLock);
        status.store(ReadyLinkStatus::Unavailable);
        xSemaphoreTake(wake, pdMS_TO_TICKS(5000));
    }
    while (!NimBLEDevice::init("")) {
        status.store(ReadyLinkStatus::Unavailable);
        xSemaphoreTake(wake, pdMS_TO_TICKS(5000));
    }
    NimBLEDevice::setMTU(247);
    // RC31: the Bluetooth check measured -87 to -97 dBm. Transmit at the
    // S3's maximum (+20 dBm, up from the +9 dBm default) to reduce resends.
    NimBLEDevice::setPower(20);
    NimBLEScan* scan = NimBLEDevice::getScan();
    scan->setActiveScan(true);
    NimBLEClient* client = nullptr;
    while (!(client = NimBLEDevice::createClient())) {
        status.store(ReadyLinkStatus::Unavailable);
        xSemaphoreTake(wake, pdMS_TO_TICKS(5000));
    }
    client->setConnectTimeout(12000);
    client->setConnectionParams(connIntervalMin, connIntervalMax, connLatency, connTimeout);
    for (;;) {
        persistSetReport();
        schedulePickupReport();
        persistDiagnostic(nowMs());
        if (pairCommandPending()) processPairRequest(*scan, *client);
        // Physical-release recovery always takes precedence over a saved manual
        // hold or auto-connect setting and is bound to the journal's owner.
        if (pairConfig.name[0] && (recoveryPending || manualConnect ||
                                  (pairConfig.automatic && !pairConfig.manualHold))) {
            status.store(ReadyLinkStatus::Searching);
            const bool explicitAttempt = manualConnect;
            manualConnect = false;
            const bool connected = findAndConnect(*scan, *client);
            scan->clearResults();
            if (connected && client->isConnected()) {
                // handleConnected processes a newly arrived picker action before
                // reads, subscriptions, lighting or start commands.
                handleConnected(*client, scan);
            } else if (explicitAttempt && !pairCommandPending()) {
                portENTER_CRITICAL(&repLock);
                pairView.message = "Check trainer power and connection";
                portEXIT_CRITICAL(&repLock);
            }
        }
        status.store(ReadyLinkStatus::Unavailable);
        portENTER_CRITICAL(&repLock);
        publishConfigLocked();
        portEXIT_CRITICAL(&repLock);
        if (!pairCommandPending()) xSemaphoreTake(wake, pdMS_TO_TICKS(1500));
    }
}
}  // namespace ready_link

// RC35: the last diagnostic temperatures, if read in the last 30 seconds.
inline ready_fault::Temperatures readyLinkTemperatures() {
    portENTER_CRITICAL(&ready_link::repLock);
    ready_fault::Temperatures t = ready_link::liveTemps;
    const bool fresh = ready_link::liveTempsAt && ready_link::nowMs() - ready_link::liveTempsAt < 30000;
    portEXIT_CRITICAL(&ready_link::repLock);
    if (!fresh) t.count = 0;
    return t;
}

inline ready_fault::Record readyLinkLastFault(uint32_t& revision) {
    portENTER_CRITICAL(&ready_link::repLock);
    const auto copy = ready_link::lastFault;
    revision = ready_link::faultRevision.load();
    portEXIT_CRITICAL(&ready_link::repLock);
    return copy;
}

// Explicit USB requests only. Polling the report has no side effects and a
// completed or interrupted window cannot run again until a new session begins.
inline bool readyLinkBenchStart(unsigned window) {
    using namespace ready_link;
    using ready_bench::State;
    if (window != 1 && window != 2) return false;
    portENTER_CRITICAL(&repLock);
    if (bench.current && nowMs() - bench.lastActivity >= ready_bench::lockTimeoutMs)
        closeBenchLocked("Benchmark lock expired", nowMs());
    const bool idle = countable && journalReady && !pairingLocked() && !pairView.busy &&
                      pairRequest.action == ready_pairing::Action::None;
    const bool first = window == 1 && !bench.current;
    const bool second = window == 2 && bench.current == 1 && bench.windows[0].state == State::Complete;
    const bool accepted = idle && (first || second);
    const bool alreadyRunning = idle && bench.current == window && bench.windows[window - 1].state == State::Running;
    if (accepted) {
        if (first) bench = {};
        bench.current = window;
        bench.lastActivity = nowMs();
        bench.windows[window - 1].state = State::Running;
        ++countRevision;
        ++setupGeneration;
        clearVoiceLocked();
        reps.armed = false;
        reps.pickupPrompt = ready_reps::PickupPrompt::None;
        reps.pickupBlocker = benchDetail;
        readyDetail = benchDetail;
    }
    portEXIT_CRITICAL(&repLock);
    return accepted || alreadyRunning;
}

inline void readyLinkBenchEnd() {
    portENTER_CRITICAL(&ready_link::repLock);
    ready_link::closeBenchLocked("Benchmark closed", ready_link::nowMs());
    portEXIT_CRITICAL(&ready_link::repLock);
}

template<class Output>
inline void readyLinkPrintBench(Output& out) {
    portENTER_CRITICAL(&ready_link::repLock);
    const auto snapshot = ready_link::bench;
    portEXIT_CRITICAL(&ready_link::repLock);
    ready_bench::print(out, snapshot);
}

template<class Output>
inline void readyLinkPrintSavedSetReport(Output& out) {
    portENTER_CRITICAL(&ready_link::repLock);
    const auto saved = ready_link::setReports;
    const auto pickup = ready_link::pickupReport;
    const bool partialExport = ready_link::pickupReportLoaded && ready_link::setupStoreUnavailable;
    const bool pickupReadError = ready_link::pickupReadError;
    const bool pickupStoreError = ready_link::pickupWriteFailed || ready_link::pickupWriterFailed;
    const bool loaded = ready_link::reportLoaded;
    const bool readError = ready_link::reportReadError;
    const bool writeError = ready_link::reportWriteFailed;
    portEXIT_CRITICAL(&ready_link::repLock);
    if (!loaded && !partialExport) { out.println("Report storage is loading."); return; }
    if (pickupReadError) out.println("Saved motion pickup record unavailable.");
    if (pickupStoreError) out.println("Motion pickup write unavailable. Recent events may only be in memory.");
    if (!pickupReadError || pickup.latest.number)
        ready_pickup_report::print(out, "Last motion pickup transition", pickup.latest);
    if (!pickupReadError || pickup.reset.number)
        ready_pickup_report::print(out, "Last motion pickup reset", pickup.reset);
    if (!loaded) { out.println("Saved set report unavailable."); return; }
    if (readError) out.println("Previous set report is unreadable.");
    if (writeError) out.println("Set report write failed; recent details may only be in memory.");
    if (!saved.latest.number) {
        if (!readError) out.println("No set report recorded.");
        return;
    }
    out.println("Latest set");
    ready_set_report::printRecord(out, saved.latest);
    if (saved.interrupted.number == saved.latest.number) out.println("Last interrupted set: same as latest set");
    else if (saved.interrupted.number) {
        out.println("Last interrupted set");
        ready_set_report::printRecord(out, saved.interrupted);
    } else out.println("Last interrupted set: none recorded");
}

// RC32: the waiting message on screen and the forces behind it.
template <class Output>
inline void readyLinkPrintLiveCheck(Output& out) {
    portENTER_CRITICAL(&ready_link::repLock);
    const auto s = ready_link::liveCheck;
    const bool connected = ready_link::countable;
    portEXIT_CRITICAL(&ready_link::repLock);
    out.println("Live check");
    if (!connected) { out.println("  Trainer not connected."); return; }
    if (ready_perf::lastRssi) out.printf("  Signal now: %d dBm\r\n", int(ready_perf::lastRssi));
    ready_set_history::printStuck(out, s, true);
}

// RC31: the saved report, then the speed of the latest set from memory.
template <class Output>
inline void readyLinkPrintLastSetReport(Output& out) {
    portENTER_CRITICAL(&ready_link::repLock);
    const bool loading = !ready_link::reportLoaded &&
        !(ready_link::pickupReportLoaded && ready_link::setupStoreUnavailable);
    portEXIT_CRITICAL(&ready_link::repLock);
    readyLinkPrintSavedSetReport(out);
    if (!loading) ready_perf::printSetSummary(out, ready_link::nowMs());
    // RC32: what the dial is checking right now, then the saved history.
    readyLinkPrintLiveCheck(out);
    static ready_set_history::Saved copy;
    portENTER_CRITICAL(&ready_link::repLock);
    const bool loaded = ready_link::historyLoaded;
    const bool readError = ready_link::historyReadError, writeError = ready_link::historyWriteFailed;
    const bool ready = ready_link::historyReady;
    if (loaded) copy = ready_link::history;
    portEXIT_CRITICAL(&ready_link::repLock);
    if (!loaded) { out.println("Set history is loading."); return; }
    if (!ready) out.println("Set history storage unavailable; showing this session only.");
    if (readError) out.println("Saved set history was unreadable and has been restarted.");
    if (writeError) out.println("Set history write failed; recent sets may only be in memory.");
    ready_set_history::print(out, copy);
}

inline void readyLinkBegin() {
    if (ready_link::worker) return;
    if (!ready_link::pickupWriter) {
        if (!ready_link::pickupWake) ready_link::pickupWake = xSemaphoreCreateBinary();
        ready_link::pickupWriterFailed = !ready_link::pickupWake ||
            xTaskCreate(ready_link::runPickupWriter, "pickup-report", 3072, nullptr, 1, &ready_link::pickupWriter) != pdPASS;
    }
    if (!ready_link::wake) ready_link::wake = xSemaphoreCreateBinary();
    if (!ready_link::wake ||
        // RC31: keep the Bluetooth worker on core 0 with the Bluetooth stack,
        // away from the screen loop and the voice recognizer on core 1, above
        // the recognizer's audio feed (priority 5) and below NimBLE's host task.
        xTaskCreatePinnedToCore(ready_link::run, "trainer-link", 6144, nullptr, 6, &ready_link::worker, 0) != pdPASS) {
        ready_link::status.store(ReadyLinkStatus::Unavailable);
    }
}

inline void readyLinkEnableUsbTrace(bool enabled) {
    portENTER_CRITICAL(&ready_link::repLock);
    ready_link::usbTraceEnabled = enabled;
    ready_link::usbTrace = {};
    portEXIT_CRITICAL(&ready_link::repLock);
}

inline ready_set_trace::Snapshot readyLinkUsbTrace() {
    portENTER_CRITICAL(&ready_link::repLock);
    auto view = ready_link::usbTrace;
    view.phase = ready_link::reps.phase;
    view.warmup = ready_link::reps.warmup;
    view.goal = ready_link::reps.warmupTarget;
    view.working = ready_link::reps.working;
    portEXIT_CRITICAL(&ready_link::repLock);
    return view;
}

inline ReadyLinkStatus readyLinkStatus() {
    return ready_link::status.load();
}

inline ready_pairing::View readyLinkPairing() {
    portENTER_CRITICAL(&ready_link::repLock);
    auto result = ready_link::pairView;
    result.locked = ready_link::pairingLocked();
    portEXIT_CRITICAL(&ready_link::repLock);
    return result;
}

namespace ready_link {
inline bool queuePairRequest(ready_pairing::Action action, const char* name = nullptr, bool enabled = false) {
    using ready_pairing::Action;
    portENTER_CRITICAL(&repLock);
    bool allowed = pairLoaded && !pairView.busy && !pairingLocked() && !bench.current;
    if (allowed && (action == Action::Connect || action == Action::Disconnect || action == Action::Forget))
        allowed = pairView.trainer[0] != 0;
    if (allowed && action == Action::Select) {
        allowed = false;
        if (ready_pairing::validName(name))
            for (int i = 0; i < pairView.count; ++i)
                if (!std::strcmp(name, pairView.devices[i])) { allowed = true; break; }
    }
    if (allowed) {
        pairRequest = {};
        pairRequest.action = action;
        pairRequest.enabled = enabled;
        if (action == Action::Select) ready_pairing::copyName(pairRequest.name, name);
        pairView.busy = true;
        pairView.searching = action == Action::Search;
        pairView.message = pairView.searching ? "Searching for trainers" : "Updating Bluetooth";
        clearVoiceLocked();
        reps.armed = false;
        ++countRevision; // Invalidate an in-flight read taken before this action.
    }
    portEXIT_CRITICAL(&repLock);
    if (allowed && wake) xSemaphoreGive(wake);
    return allowed;
}
} // namespace ready_link

inline bool readyLinkSearch() { return ready_link::queuePairRequest(ready_pairing::Action::Search); }
inline bool readyLinkSelect(const char* name) { return ready_link::queuePairRequest(ready_pairing::Action::Select, name); }
inline bool readyLinkConnect() { return ready_link::queuePairRequest(ready_pairing::Action::Connect); }
inline bool readyLinkDisconnect() { return ready_link::queuePairRequest(ready_pairing::Action::Disconnect); }
inline bool readyLinkSetAutoConnect(bool enabled) {
    return ready_link::queuePairRequest(ready_pairing::Action::AutoConnect, nullptr, enabled);
}
inline bool readyLinkForget() { return ready_link::queuePairRequest(ready_pairing::Action::Forget); }

inline void readyLinkSetLed(const uint32_t* colors, float brightness, bool cycle = false) {
    if (!colors || !(brightness >= 0.0f && brightness <= 1.0f)) return;
    portENTER_CRITICAL(&ready_link::ledLock);
    auto& choice = ready_link::selected;
    choice.colors = {colors[0], colors[1], colors[2]};
    choice.brightness = brightness;
    choice.cycle = cycle;
    if (++choice.revision == 0) ++choice.revision;
    ready_link::ledStatus = ReadyLedStatus::Pending;
    portEXIT_CRITICAL(&ready_link::ledLock);
}

inline ReadyLedStatus readyLinkLedStatus() {
    portENTER_CRITICAL(&ready_link::ledLock);
    const auto result = ready_link::ledStatus;
    portEXIT_CRITICAL(&ready_link::ledLock);
    return result;
}

// Called from the UI task. An active scan or connection attempt continues.
inline void readyLinkRetry() {
    if (!ready_link::worker) readyLinkBegin();
    if (ready_link::wake && readyLinkStatus() == ReadyLinkStatus::Unavailable) {
        xSemaphoreGive(ready_link::wake);
    }
}

inline ready_reps::View readyLinkReps() {
    portENTER_CRITICAL(&ready_link::repLock);
    auto view = ready_link::reps;
    const uint32_t sampled = ready_link::lastLoadMs;
    portEXIT_CRITICAL(&ready_link::repLock);
    if (view.load.currentTenthsLb >= 0 && ready_link::nowMs() - sampled > ready_motion::Counter::maxGapMs)
        view.load.clearCurrent();
    return view;
}

inline void readyLinkEnablePickup(bool enabled) {
    portENTER_CRITICAL(&ready_link::repLock);
    if (ready_link::pickupEnabled != enabled) ++ready_link::setupGeneration;
    ready_link::pickupEnabled = enabled;
    if (!enabled) {
        ready_link::clearVoiceLocked();
        ready_link::reps.armed = false;
        ready_link::cancelOrStopLocked();
    }
    portEXIT_CRITICAL(&ready_link::repLock);
}

inline bool readyLinkTryBrowse(bool idleOnly = false) {
    portENTER_CRITICAL(&ready_link::repLock);
    const bool idle = ready_link::reps.phase == ready_reps::Phase::Idle &&
                      ready_link::reps.source == ready_reps::Source::Idle;
    const bool allowed = idleOnly ? idle && !ready_link::reps.bootStopPending && !ready_link::recoveryPending :
                                   idle || ready_link::reps.returningToDeck();
    if (allowed) {
        ++ready_link::setupGeneration;
        ready_link::clearVoiceLocked();
        ready_link::pickupEnabled = false;
        ready_link::reps.armed = false;
    }
    portEXIT_CRITICAL(&ready_link::repLock);
    return allowed;
}

inline void readyLinkSetWorkout(bool eligible, double targetLb, int progressionKg, unsigned countdownSeconds,
                               int mode = ready_modes::kOldSchool, int echoLevel = 0, int eccentricPercent = 100,
                               int stallSeconds = 0, bool countdownEnabled = true) {
    portENTER_CRITICAL(&ready_link::repLock);
    auto& old = ready_link::selection;
    if (old.eligible != eligible || old.targetLb != targetLb || old.progressionKg != progressionKg ||
        old.seconds != countdownSeconds || old.mode != mode || old.echoLevel != echoLevel ||
        old.eccentricPercent != eccentricPercent || old.stallSeconds != stallSeconds ||
        old.countdownEnabled != countdownEnabled) {
        ++ready_link::setupGeneration;
        old = {eligible, targetLb, progressionKg, countdownSeconds, mode, echoLevel, eccentricPercent,
               stallSeconds, countdownEnabled};
        ready_link::clearVoiceLocked();
        ready_link::reps.armed = false;
        ready_link::cancelOrStopLocked(false, ready_link::Cause::SelectionChanged);
    }
    portEXIT_CRITICAL(&ready_link::repLock);
}

inline void readyLinkSetVoice(bool startEnabled, bool stopEnabled, bool available) {
    portENTER_CRITICAL(&ready_link::repLock);
    if (ready_link::voiceStartEnabled != startEnabled || ready_link::voiceStopEnabled != stopEnabled ||
        ready_link::voiceAvailable != available) {
        const bool changedStart = ready_link::voiceStartEnabled != startEnabled;
        ++ready_link::setupGeneration;
        ready_link::clearVoiceLocked();
        ready_link::voiceStartEnabled = startEnabled;
        ready_link::voiceStopEnabled = stopEnabled;
        ready_link::voiceAvailable = available;
        ready_link::reps.armed = false;
        if ((changedStart || (startEnabled && !available)) &&
            (ready_link::reps.phase == ready_reps::Phase::Countdown ||
             ready_link::reps.phase == ready_reps::Phase::Starting))
            ready_link::cancelOrStopLocked(false, ready_link::Cause::VoiceSettingsChanged);
    }
    portEXIT_CRITICAL(&ready_link::repLock);
}

inline ready_voice::Context readyLinkVoiceContext() {
    portENTER_CRITICAL(&ready_link::repLock);
    const ready_voice::Context context{ready_link::voiceIntentLocked(), ready_link::voiceGeneration};
    portEXIT_CRITICAL(&ready_link::repLock);
    return context;
}

inline bool readyLinkVoiceCommand(ready_voice::Intent command, uint32_t generation) {
    using ready_voice::Intent;
    portENTER_CRITICAL(&ready_link::repLock);
    const bool accepted = (command == Intent::Start || command == Intent::Stop) &&
                          generation == ready_link::voiceGeneration && command == ready_link::voiceIntentLocked();
    if (accepted && command == Intent::Start) {
        ready_link::voiceRequestAt = ready_link::nowMs();
        ready_link::voiceStartPending = true;
    } else if (accepted) {
        ready_link::cancelOrStopLocked(true, ready_link::Cause::VoiceStop);
    }
    portEXIT_CRITICAL(&ready_link::repLock);
    return accepted;
}

inline bool readyLinkBeginCount(ready_reps::Source source) {
    portENTER_CRITICAL(&ready_link::repLock);
    const bool canStart = source == ready_reps::Source::Motion && ready_link::countable && !ready_link::bench.current &&
        !ready_link::reps.bootStopPending &&
        ready_link::reps.phase == ready_reps::Phase::Idle && ready_link::reps.source == ready_reps::Source::Idle;
    if (canStart) {
        ready_link::idleLocked();
        ready_link::reps.source = source;
        ready_link::reps.setupSeconds = ready_link::cableTestSeconds;
    }
    portEXIT_CRITICAL(&ready_link::repLock);
    return canStart;
}

// A retained copy survives a failed retry or disconnect after RESET was acknowledged.
inline bool readyLinkTakeFinishedSet(ready_reps::View& finished, bool holdPickup) {
    portENTER_CRITICAL(&ready_link::repLock);
    const bool present = ready_link::pendingFinish.ended;
    if (present) {
        finished = ready_link::pendingFinish;
        ready_link::pendingFinish = {};
        if (holdPickup) ready_link::pickupEnabled = false;
    }
    portEXIT_CRITICAL(&ready_link::repLock);
    return present;
}

// RC34: the set-ending options from Settings. Cheap; the UI calls it each pass.
inline void readyLinkSetEndOptions(int stopAtTopReps, bool speedAutoEnd) {
    ready_link::stopAtTopReps.store(stopAtTopReps, std::memory_order_relaxed);
    ready_link::speedAutoEnd.store(speedAutoEnd, std::memory_order_relaxed);
}

// Bind recovery actions to the state the user saw. A normal stop has no button.
inline bool readyLinkEndCount(ready_reps::Phase expected) {
    using ready_reps::Phase;
    portENTER_CRITICAL(&ready_link::repLock);
    bool accepted = ready_link::reps.phase == expected;
    if (accepted) {
        if (ready_link::reps.source == ready_reps::Source::Motion || expected == Phase::StartFailed) {
            ready_link::idleLocked();
        } else if (expected == Phase::StopUnknown && ready_link::countable) {
            ready_link::noteReportFlagLocked(ready_set_report::ManualRetry | ready_set_report::DeckRequired);
            ready_link::cleanEnd = false;
            ready_link::resetStopBudget = true;
            ready_link::setPhaseLocked(Phase::Stopping);
        } else if (expected == Phase::Countdown || expected == Phase::Starting || expected == Phase::Active) {
            ready_link::cancelOrStopLocked(true, ready_link::Cause::TouchStop);
        } else {
            accepted = false;
        }
    }
    portEXIT_CRITICAL(&ready_link::repLock);
    return accepted;
}

inline void readyLinkRetryStop() {
    using ready_reps::Phase;
    portENTER_CRITICAL(&ready_link::repLock);
    const auto phase = ready_link::reps.phase;
    if (ready_link::countable && !ready_link::clearingJournal &&
        (phase == Phase::StopSent || phase == Phase::StopUnknown)) {
        ready_link::noteReportFlagLocked(ready_set_report::ManualRetry | ready_set_report::DeckRequired);
        ready_link::cleanEnd = false;
        ready_link::resetStopBudget = true;
        ready_link::setPhaseLocked(Phase::Stopping);
    }
    portEXIT_CRITICAL(&ready_link::repLock);
}

inline const char* readyLinkReadiness() {
    portENTER_CRITICAL(&ready_link::repLock);
    const char* detail = ready_link::reps.bootStopPending ? "Previous stop pending. Connect trainer to clear" :
        !ready_link::countable ?
            (ready_link::pairLoaded && !ready_link::pairView.trainer[0] ? "Choose a trainer in Bluetooth" :
             ready_link::pairView.paused ? "Tap Connect to use this trainer" : "Waiting for trainer") :
        ready_link::reps.returningToDeck() ? ready_reps::deckHint(ready_link::reps.deckStatus) :
        ready_link::reps.phase == ready_reps::Phase::StopUnknown ? "Stop unconfirmed" :
        ready_link::reps.phase != ready_reps::Phase::Idle ? "Workout in progress" :
        ready_link::readyDetail;
    portEXIT_CRITICAL(&ready_link::repLock);
    return detail;
}
