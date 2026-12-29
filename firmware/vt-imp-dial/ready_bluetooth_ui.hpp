#pragma once

#include "ready_pairing.hpp"
#include <cstdio>
#include <cstring>

namespace ready_bluetooth_ui {

constexpr const char* firmware = "V1.1-custom-15deg";  // Custom color and rotation test build of VTImpDial V1.1 (after V1, internal build 37)
constexpr int benchBuild = 37;           // Run Bluetooth Check still identifies builds by number.
enum class Screen { Controls, Nearby, Forget };
enum class Command { None, Connect, Disconnect, Search, AutoConnect, AskForget, Forget, Cancel, Select };

struct Row {
    Command command = Command::None;
    const char* label = "";
    const char* identity = "";
};

inline const char* shortName(const char* name) {
    return std::strncmp(name,"Vee_",4)==0 ? name+4 : name;
}

struct Options {
    Row rows[10]{};
    int count=0;
    void add(Command command, const char* label, const char* identity="") {
        if (count < 10) rows[count++] = {command,label,identity};
    }
};

inline Options options(Screen screen, const ready_pairing::View& state) {
    Options list;
    if (screen==Screen::Forget) {
        list.add(Command::Cancel,"Keep trainer");
        if (!state.locked && !state.busy && *state.trainer)
            list.add(Command::Forget,"Confirm forget",state.trainer);
        return list;
    }
    if (screen==Screen::Nearby) {
        if (state.locked || state.busy || state.searching) {
            list.add(Command::None,state.locked ? "Trainer in use" : "Searching...");
            return list;
        }
        for (int i=0; i<state.count && i<8; ++i)
            list.add(Command::Select,shortName(state.devices[i]),state.devices[i]);
        list.add(Command::Search,state.count ? "Search again" : "No trainers · retry");
        return list;
    }
    if (state.busy) {
        list.add(Command::None,"Please wait");
        return list;
    }
    if (state.locked) {
        list.add(Command::None,"Recovery in progress");
        return list;
    }
    if (*state.trainer && !*state.connectedTrainer) list.add(Command::Connect,"Connect",state.trainer);
    list.add(Command::Search,"Search trainers");
    if (*state.connectedTrainer) list.add(Command::Disconnect,"Disconnect",state.connectedTrainer);
    list.add(Command::AutoConnect,state.autoConnect ? "Auto-connect · On" : "Auto-connect · Off");
    if (*state.trainer) list.add(Command::AskForget,"Forget trainer",state.trainer);
    return list;
}

// Preserve the displayed command and exact identity between paint and touch.
// A new scan result or a changing connection must never retarget a tap.
struct Panel {
    Screen screen=Screen::Controls;
    int focus=0;
    Command shown=Command::None;
    char shownIdentity[32]{};
    char wantConnection[32]{};
    bool dirty=true;
    void open(Screen next) {
        screen=next;
        focus=0;
        shown=Command::None;
        shownIdentity[0]=0;
        dirty=true;
    }
    void move(int direction, int count) {
        if (count>1) {
            const int next=focus+direction;
            focus=next<0 ? 0 : next>=count ? count-1 : next;
            shown=Command::None;
            dirty=true;
        }
    }
    void selectRendered(const Row& row) {
        shown=row.command;
        std::snprintf(shownIdentity,sizeof(shownIdentity),"%s",row.identity);
    }
    void watch(const char* name) { std::snprintf(wantConnection,sizeof(wantConnection),"%s",name); }
    void clearWatch() { wantConnection[0]=0; }
    bool connected(const ready_pairing::View& state) const {
        return *wantConnection && std::strcmp(wantConnection,state.connectedTrainer)==0 && !state.busy;
    }
};

} // namespace ready_bluetooth_ui
