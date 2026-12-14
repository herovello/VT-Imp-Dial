#pragma once

#include <Arduino.h>
#include <cstdint>

// RC31 speed log. Counters only; nothing here changes what the dial does.
// The trainer-link task records Bluetooth reads, the UI loop records frames
// and how long a rep notification takes to reach the screen.
namespace ready_perf {

struct Stat {
    uint32_t n = 0, max = 0;
    uint64_t sum = 0;
    void add(uint32_t v) { ++n; sum += v; if (v > max) max = v; }
    uint32_t avg() const { return n ? static_cast<uint32_t>(sum / n) : 0; }
};

enum Screen : uint8_t { Home, HomeSet, Stopwatch, Timer, Other, kScreens };
inline const char* screenName(int s) {
    static const char* names[kScreens] = {"home", "set", "stopwatch", "timer", "other"};
    return s >= 0 && s < kScreens ? names[s] : "?";
}

struct Window {
    uint32_t startedMs = 0, endedMs = 0;
    uint32_t reads = 0, fresh = 0, failed = 0, toleratedGaps = 0;
    Stat readMs;
    uint32_t longestFreshGapMs = 0;
    Stat frameUs[kScreens];
    Stat repToScreenMs;
    uint32_t maxLoopGapMs = 0;
    // RC33: received signal strength, sampled once a second (dBm, stored as positive).
    Stat rssiNeg;
    uint32_t rssiBestNeg = 0;
};

static portMUX_TYPE lock = portMUX_INITIALIZER_UNLOCKED;
static Window live, set, previousSet;
static bool setOpen = false;
static uint16_t connInterval = 0, connLatency = 0;
static int connRssi = 0;
static volatile uint32_t repSeq = 0;
static volatile uint32_t repAtMs = 0;
static uint32_t shownSeq = 0;
static bool liveLog = false;

inline void noteConnection(uint16_t interval, uint16_t latency, int rssi) {
    portENTER_CRITICAL(&lock);
    connInterval = interval; connLatency = latency; connRssi = rssi;
    portEXIT_CRITICAL(&lock);
}

inline void noteRead(uint32_t readMs, bool valid, bool fresh, uint32_t freshGapMs) {
    portENTER_CRITICAL(&lock);
    for (Window* w : {&live, &set}) {
        if (w == &set && !setOpen) continue;
        ++w->reads;
        if (!valid) ++w->failed;
        if (fresh) {
            ++w->fresh;
            if (freshGapMs > w->longestFreshGapMs) w->longestFreshGapMs = freshGapMs;
        }
        if (readMs != UINT32_MAX) w->readMs.add(readMs);
    }
    portEXIT_CRITICAL(&lock);
}

// RC33: one signal-strength sample a second from the Bluetooth worker.
static volatile int lastRssi = 0;
inline void noteRssi(int dbm) {
    if (dbm >= 0 || dbm < -127) return;
    const uint32_t neg = static_cast<uint32_t>(-dbm);
    portENTER_CRITICAL(&lock);
    lastRssi = dbm;
    for (Window* w : {&live, &set}) {
        if (w == &set && !setOpen) continue;
        w->rssiNeg.add(neg);
        if (!w->rssiBestNeg || neg < w->rssiBestNeg) w->rssiBestNeg = neg;
    }
    portEXIT_CRITICAL(&lock);
}

inline void noteToleratedGap() {
    portENTER_CRITICAL(&lock);
    ++live.toleratedGaps;
    if (setOpen) ++set.toleratedGaps;
    portEXIT_CRITICAL(&lock);
}

// Called by the link when the trainer acknowledges a start, and when the set ends.
inline void beginSet(uint32_t now) {
    portENTER_CRITICAL(&lock);
    set = {};
    set.startedMs = now;
    setOpen = true;
    portEXIT_CRITICAL(&lock);
}
inline void endSet(uint32_t now) {
    portENTER_CRITICAL(&lock);
    set.endedMs = now;
    if (setOpen) previousSet = set;
    setOpen = false;
    portEXIT_CRITICAL(&lock);
}

// RC32: copy of the last finished set's window and the connection, for the
// report history. Safe to call with another spinlock held.
inline Window lastSetWindow() {
    portENTER_CRITICAL(&lock);
    const Window w = previousSet;
    portEXIT_CRITICAL(&lock);
    return w;
}
inline void connection(uint16_t& interval, int& rssi) {
    portENTER_CRITICAL(&lock);
    interval = connInterval;
    rssi = connRssi;
    portEXIT_CRITICAL(&lock);
}

// A rep notification changed what Home should show.
inline void noteRep(uint32_t now) {
    repAtMs = now;
    repSeq = repSeq + 1;
}

inline uint32_t currentRepSeq() { return repSeq; }

// After a frame is on the panel: frame duration, and rep latency if this frame
// was drawn from a snapshot taken after the rep arrived.
inline void noteFrame(int screen, uint32_t frameUs, uint32_t seqBeforeSnapshot, uint32_t nowMs) {
    portENTER_CRITICAL(&lock);
    for (Window* w : {&live, &set}) {
        if (w == &set && !setOpen) continue;
        if (screen >= 0 && screen < kScreens) w->frameUs[screen].add(frameUs);
    }
    if (seqBeforeSnapshot != shownSeq) {
        shownSeq = seqBeforeSnapshot;
        const uint32_t latency = nowMs - repAtMs;
        live.repToScreenMs.add(latency);
        if (setOpen) set.repToScreenMs.add(latency);
    }
    portEXIT_CRITICAL(&lock);
}

inline void noteLoopGap(uint32_t gapMs) {
    portENTER_CRITICAL(&lock);
    if (gapMs > live.maxLoopGapMs) live.maxLoopGapMs = gapMs;
    if (setOpen && gapMs > set.maxLoopGapMs) set.maxLoopGapMs = gapMs;
    portEXIT_CRITICAL(&lock);
}

template <class Output>
inline void printWindow(Output& out, const Window& w, uint32_t elapsedMs, const char* prefix) {
    const uint32_t seconds10 = elapsedMs / 100 ? elapsedMs / 100 : 1;
    out.printf("%sBluetooth reads: %lu (%lu.%lu per second), fresh %lu (%lu.%lu per second), failed %lu\r\n", prefix,
               (unsigned long)w.reads, (unsigned long)(w.reads * 10 / seconds10), (unsigned long)(w.reads * 100 / seconds10 % 10),
               (unsigned long)w.fresh, (unsigned long)(w.fresh * 10 / seconds10), (unsigned long)(w.fresh * 100 / seconds10 % 10),
               (unsigned long)w.failed);
    out.printf("%sRead time avg/max: %lu/%lu ms | Longest gap between fresh readings: %lu ms | Gaps ridden out: %lu\r\n", prefix,
               (unsigned long)w.readMs.avg(), (unsigned long)w.readMs.max,
               (unsigned long)w.longestFreshGapMs, (unsigned long)w.toleratedGaps);
    out.printf("%sRep to screen avg/max: %lu/%lu ms (%lu updates) | Longest UI stall: %lu ms\r\n", prefix,
               (unsigned long)w.repToScreenMs.avg(), (unsigned long)w.repToScreenMs.max,
               (unsigned long)w.repToScreenMs.n, (unsigned long)w.maxLoopGapMs);
    if (w.rssiNeg.n)
        out.printf("%sSignal avg/worst/best: -%lu/-%lu/-%lu dBm (%lu samples)\r\n", prefix,
                   (unsigned long)w.rssiNeg.avg(), (unsigned long)w.rssiNeg.max,
                   (unsigned long)w.rssiBestNeg, (unsigned long)w.rssiNeg.n);
    out.printf("%sFrame time avg/max ms:", prefix);
    bool any = false;
    for (int s = 0; s < kScreens; ++s) {
        const auto& f = w.frameUs[s];
        if (!f.n) continue;
        any = true;
        out.printf(" %s %lu.%lu/%lu.%lu (%lu)", screenName(s),
                   (unsigned long)(f.avg() / 1000), (unsigned long)(f.avg() / 100 % 10),
                   (unsigned long)(f.max / 1000), (unsigned long)(f.max / 100 % 10), (unsigned long)f.n);
    }
    out.printf("%s\r\n", any ? "" : " none drawn");
}

template <class Output>
inline void printConnection(Output& out, const char* prefix) {
    portENTER_CRITICAL(&lock);
    const uint16_t interval = connInterval, latency = connLatency;
    const int rssi = connRssi;
    portEXIT_CRITICAL(&lock);
    if (!interval) out.printf("%sConnection: not measured yet\r\n", prefix);
    else out.printf("%sConnection interval: %u.%02u ms | Peripheral latency: %u | RSSI at connect: %d dBm\r\n", prefix,
                    unsigned(interval * 125 / 100), unsigned(interval * 125 % 100), unsigned(latency), rssi);
}

// Set summary for the USB report: the set in progress, or the last one.
template <class Output>
inline void printSetSummary(Output& out, uint32_t now) {
    portENTER_CRITICAL(&lock);
    const bool open = setOpen;
    const Window w = open ? set : previousSet;
    portEXIT_CRITICAL(&lock);
    out.println(open ? "Speed (set in progress)" : "Speed (latest set)");
    if (!w.startedMs) {
        out.println("  No set measured since the dial started.");
        printConnection(out, "  ");
        return;
    }
    const uint32_t elapsed = (open ? now : w.endedMs) - w.startedMs;
    out.printf("  Set length: %lu ms\r\n", (unsigned long)elapsed);
    printWindow(out, w, elapsed, "  ");
    printConnection(out, "  ");
}

// Live log, one block per second while enabled over USB ('T').
template <class Output>
inline bool serviceLiveLog(Output& out, uint32_t now) {
    if (!liveLog) return false;
    if (now - live.startedMs < 1000) return false;
    portENTER_CRITICAL(&lock);
    const Window w = live;
    live = {};
    live.startedMs = now;
    portEXIT_CRITICAL(&lock);
    out.printf("IMP-DIAL-SPEED t=%lu ms\r\n", (unsigned long)now);
    printWindow(out, w, now - w.startedMs, "  ");
    printConnection(out, "  ");
    return true;
}

inline void setLiveLog(bool on, uint32_t now) {
    portENTER_CRITICAL(&lock);
    liveLog = on;
    live = {};
    live.startedMs = now;
    portEXIT_CRITICAL(&lock);
}

}  // namespace ready_perf
