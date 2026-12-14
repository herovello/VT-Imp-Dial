#pragma once

// UI-task state. Clock commands cannot initiate a trainer write.
ready_clocks::Clocks toolClocksState;
uint32_t clockVoiceGeneration = 1;
static const char* clockVoiceLabel = nullptr;
static uint32_t clockVoiceAt = 0;
static ready_face::Page voiceLabelPage = ready_face::Page::Ready;
constexpr uint32_t clockFeedbackMs = 1500;
static bool clockDirty = true, secondTimerBuzz = false;
static ready_clocks::State clockStateOnScreen=ready_clocks::State::Ready;
static uint32_t timerBuzzAt = 0, clockSaveAt = 0;
static int savedClockSlot = -1;
static int previousClockTurn = 0;
static uint32_t previousClockTurnAt = 0;

inline bool isClockPage() { return ready_face::clockPage(page); }

inline ready_clocks::State displayedClockState() {
    return page == ready_face::Page::Timer ? toolClocksState.timer : toolClocksState.watch;
}

inline bool editableTimer() {
    return toolClocksState.timer==ready_clocks::State::Ready || toolClocksState.timer==ready_clocks::State::Finished;
}

inline void selectClockDuration(int seconds) {
    toolClocksState.select(seconds);
    savedClockSlot=-1;
    ++clockVoiceGeneration;
    clockDirty=true;
}

inline ready_voice::Intent clockAllowedVoice() {
    using I = ready_voice::Intent;
    using S = ready_clocks::State;
    if (!(reviewPrefs.clockMask & ready_face::clockBit(page))) return I::None;
    if (page==ready_face::Page::Stopwatch) {
        switch (toolClocksState.watch) {
            case S::Ready: return I::Start;
            case S::Running: return I::Lap | I::Pause | I::Stop;
            case S::Paused: return I::Resume | I::Start | I::Reset;
            case S::Finished: return I::None;
        }
    }
    switch(toolClocksState.timer) {
        case S::Ready: return I::Start;
        case S::Running: return I::Stop | I::Pause;
        case S::Paused: return I::Resume | I::Start | I::Stop | I::Reset;
        case S::Finished: return I::Repeat | I::Reset;
    }
    return I::None;
}

inline bool clockCommand(ready_clocks::Command cmd) {
    if (!(reviewPrefs.clockMask & ready_face::clockBit(page))) return false;
    const auto before = displayedClockState();
    const bool wasLapFull = toolClocksState.lapFull;
    const bool accepted=page==ready_face::Page::Timer ? toolClocksState.timerCommand(cmd) : toolClocksState.watchCommand(cmd);
    if (toolClocksState.lapFull != wasLapFull) clockDirty=true;
    if (accepted) {
        savedClockSlot=-1;
        if (displayedClockState()!=before) ++clockVoiceGeneration;
        clockDirty=true;
    }
    return accepted;
}
inline bool dispatchClockVoice(ready_voice::Intent heard, uint32_t capturedAt) {
    using I = ready_voice::Intent;
    using C = ready_clocks::Command;
    if (!ready_voice::allows(clockAllowedVoice(),heard)) return false;
    if (page==ready_face::Page::Stopwatch) {
        // The UI has advanced the stopwatch to c.updated. Clock SR reports
        // may have accumulated during display I/O. Apply each split, pause
        // and resume at capture time, including a spoken Start before Lap.
        auto& c = toolClocksState;
        const uint32_t since = c.updated-capturedAt;
        const uint32_t age = since < 0x80000000u ? since : 0;
        if (heard==I::Start || heard==I::Resume) {
            if (!clockCommand(C::Start)) return false;
            c.elapsedMs+=age;
            return true;
        }
        if (heard==I::Reset) return clockCommand(C::Reset);
        const uint64_t elapsedAtWord = c.elapsedMs-std::min<uint64_t>(age,c.elapsedMs);
        if (heard==I::Lap) {
            const bool recorded = c.recordLap(elapsedAtWord);
            clockDirty=true;
            return recorded;
        }
        if (!clockCommand(C::Stop)) return false; // Pause and Stop hold the total.
        c.elapsedMs=std::max(elapsedAtWord,c.lastLapAt);
        return true;
    }
    switch (heard) {
        case I::Start:
        case I::Resume: return clockCommand(C::Start);
        case I::Stop: return clockCommand(C::Stop);
        case I::Repeat: return clockCommand(C::Repeat);
        case I::Pause: return clockCommand(C::Pause);
        case I::Reset: return clockCommand(C::Reset);
        default: return false;
    }
}

inline void turnTimer(int direction,uint32_t stamp) {
    if (!editableTimer()) return;
    const bool fast=direction==previousClockTurn && stamp-previousClockTurnAt<95000;
    previousClockTurn=direction;
    previousClockTurnAt=stamp;
    selectClockDuration(toolClocksState.duration + direction*(fast?15:1));
}

struct ClockControlHit {
    int centerX = -1, underlineY = 0, preset = -1;
};
static ClockControlHit pressedClockControl;

inline ClockControlHit clockControlAt(int x, int y) {
    using S = ready_clocks::State;
    // Completion can replace the two running buttons with Repeat before the
    // next paint. A touch belongs to the controls the user actually saw.
    if (!isClockPage() || ready_face::lastPage!=int(page) || clockStateOnScreen!=displayedClockState()) return {};
    if (page==ready_face::Page::Timer && reviewPrefs.timerPresets && editableTimer()) {
        const int slot = ready_face::clockPresetAt(x, y);
        if (slot >= 0) return {110+70*slot,247,slot};
    }
    if (y<264 || y>314) return {};
    const auto state = displayedClockState();
    if (state==S::Ready || state==S::Finished) {
        if (x>=118 && x<=242) return {180,303};
    } else {
        if (x>=56 && x<=174) return {115,303};
        if (x>=186 && x<=304) return {245,303};
    }
    return {};
}

inline void updateClockPress(bool sameControlPage) {
    int x, y;
    const auto hit = sameControlPage && touch_retry::tapOrigin(x,y) ? clockControlAt(x,y) : ClockControlHit{};
    if (hit.centerX != pressedClockControl.centerX || hit.underlineY != pressedClockControl.underlineY) {
        pressedClockControl = hit;
        clockDirty = true;
    }
}

inline void clockTouch(int x,int y,bool hold) {
    using S=ready_clocks::State;
    using C=ready_clocks::Command;
    const auto hit = clockControlAt(x,y);
    if (hit.centerX < 0) return;
    const bool timer=page==ready_face::Page::Timer;
    const int slot=hit.preset;
    if (slot>=0) {
        if (!hold) selectClockDuration(toolClocksState.presets[slot]);
        else {
            const int seconds=toolClocksState.duration;
            saveFailed=!storageReady || settings.putInt(ready_clocks::presetKeys[slot],seconds)!=sizeof(int32_t);
            if (!saveFailed) {
                toolClocksState.presets[slot]=seconds;
                savedClockSlot=slot;
                clockSaveAt=millis();
            }
            clockDirty=true;
        }
        return;
    }
    if (hold) return;
    const S state=displayedClockState();
    if (hit.centerX==180) {
        clockCommand(state==S::Ready ? C::Start : C::Repeat);
    } else if (hit.centerX==115) {
        clockCommand(state==S::Paused ? C::Start : (timer ? C::Pause : C::Stop));
    } else {
        clockCommand(timer ? C::Stop : (state==S::Paused ? C::Reset : C::Lap));
    }
}

inline bool timerMayBuzz() {
    if (!(reviewPrefs.clockMask & ready_menu::timerBit) || !reviewPrefs.vibration || stallFlashVisible) return false;
    const auto reps=readyLinkReps();
    return !reps.stallStopped && !reps.bootStopPending && reps.phase!=ready_reps::Phase::StopUnknown;
}

inline void advanceClocks(uint32_t now) {
    static bool previouslyEnabled=true;
    const bool timerEnabled = reviewPrefs.clockMask & ready_menu::timerBit;
    if (!timerEnabled && previouslyEnabled) {
        secondTimerBuzz=false;
        savedClockSlot=-1;
        ++clockVoiceGeneration;
        clockDirty=true;
    }
    previouslyEnabled=timerEnabled;
    if (toolClocksState.advance(now)) {
        if (timerMayBuzz()) {
            ready_haptic::pulse(true,ready_haptic::alert750ms);
            timerBuzzAt=now; secondTimerBuzz=true;
        }
        if (page == ready_face::Page::Timer) {
            ++clockVoiceGeneration;
            clockDirty=true;
        }
    }
    if (secondTimerBuzz && now-timerBuzzAt>=1000) {
        secondTimerBuzz=false;
        if (now-timerBuzzAt<2000 && timerMayBuzz()) ready_haptic::pulse(true,ready_haptic::alert750ms);
    }
    if (savedClockSlot>=0 && now-clockSaveAt>=900) {
        savedClockSlot=-1; clockDirty=true;
    }
}

inline uint64_t displayedClockSeconds() {
    if (page == ready_face::Page::Stopwatch) return toolClocksState.elapsedMs/1000;
    return (toolClocksState.remainingMs+999)/1000;
}

inline ready_clocks::View clockView(uint32_t now) {
    ready_clocks::View view;
    view.pressX=pressedClockControl.centerX;
    view.pressY=pressedClockControl.underlineY;
    const auto& c=toolClocksState;
    view.state=displayedClockState();
    view.seconds=displayedClockSeconds();
    if (page==voiceLabelPage && now-clockVoiceAt<clockFeedbackMs) view.voiceFeedback=clockVoiceLabel;
    view.showPresets=reviewPrefs.timerPresets;
    if (page==ready_face::Page::Stopwatch) {
        view.topLap = c.topLap;
        view.lapFull = c.lapFull;
        view.progress = ready_clocks::watchProgress(c.elapsedMs);
        for (unsigned row = 0; row < ready_clocks::visibleLaps && row < c.topLap; ++row)
            view.lapRowsMs[row] = c.lapTime(c.topLap - row);
        return view;
    }
    view.progress=c.timer==ready_clocks::State::Finished ? 0 : ready_clocks::timerProgress(c.remainingMs,c.duration);
    view.justSaved=savedClockSlot; view.presets=c.presets;
    for (int i=0;i<3;++i) if (c.presets[i]==c.duration && view.selectedPreset<0) view.selectedPreset=i;
    return view;
}

inline bool clockNeedsPaint(uint32_t now) {
    static uint64_t lastSeconds=0;
    static int lastProgress=-1;
    if (!isClockPage() || voiceLabelPage != page || now-clockVoiceAt>=clockFeedbackMs) {
        if (clockVoiceLabel) { clockVoiceLabel=nullptr; clockDirty=true; }
    }
    if (!isClockPage()) return false;
    const uint64_t seconds = displayedClockSeconds();
    // RC32: the Timer ring also repaints when it advances a step (8 times a second).
    // RC34: so does the Stopwatch ring. The Timer's circling light is gone.
    const auto& c=toolClocksState;
    const int progress = page==ready_face::Page::Timer ?
        (c.timer==ready_clocks::State::Finished ? 0 : ready_clocks::timerProgress(c.remainingMs,c.duration)) :
        ready_clocks::watchProgress(c.elapsedMs);
    const bool changed = clockDirty || seconds != lastSeconds || progress != lastProgress;
    lastSeconds = seconds;
    lastProgress = progress;
    clockDirty = false;
    return changed;
}
