#pragma once

#include <cstddef>
#include <cstring>

namespace ready_pairing {
constexpr std::size_t nameSize = 32;
constexpr int maxDevices = 8;
// Public builds carry no trainer name. Only the original RC2 owner firmware
// stored a single built-in trainer, and every dial since saves its own choice.
constexpr char legacyTrainer[] = "";

struct View {
    char trainer[nameSize]{};
    char connectedTrainer[nameSize]{};
    char devices[maxDevices][nameSize]{};
    int count = 0;
    bool autoConnect = true;
    bool paused = false;
    bool searching = false;
    bool locked = false;
    bool busy = true;
    const char* message = "Starting Bluetooth";
};

// Only full, printable trainer identifiers fit the picker or the recovery journal.
// Truncating a long advertised name could associate it with a different trainer.
inline bool validName(const char* name) {
    if (!name || std::strncmp(name, "Vee_", 4) || !name[4] || std::strlen(name) >= nameSize) return false;
    for (const char* p = name + 4; *p; ++p) {
        const char c = *p;
        if (!((c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') ||
              (c >= 'a' && c <= 'z') || c == '_' || c == '-')) return false;
    }
    return true;
}

inline void copyName(char (&out)[nameSize], const char* name) {
    const std::size_t n = std::strlen(name);
    if (n >= nameSize) { out[0] = 0; return; }
    std::memcpy(out, name, n + 1);
}

struct Config {
    char name[nameSize] = "";  // No built-in trainer: the owner picks one
    bool automatic = true;
    bool manualHold = false;
};

// A single NVS string commits the device and both reconnect flags together.
// A forgotten trainer is an explicitly stored empty name.
inline bool decodeConfig(const char* s, Config& result) {
    if (!s || std::strlen(s) < 3 || (s[0] != '0' && s[0] != '1') ||
        (s[1] != '0' && s[1] != '1') || s[2] != ':' || (s[3] && !validName(s + 3))) return false;
    copyName(result.name, s + 3);
    result.automatic = s[0] == '1';
    result.manualHold = s[1] == '1';
    return true;
}

inline void encodeConfig(const Config& c, char (&out)[nameSize + 3]) {
    out[0] = c.automatic ? '1' : '0';
    out[1] = c.manualHold ? '1' : '0';
    out[2] = ':';
    std::memcpy(out + 3, c.name, std::strlen(c.name) + 1);
}

enum class Action { None, Search, Select, Connect, Disconnect, AutoConnect, Forget };
struct Request {
    Action action = Action::None;
    char name[nameSize]{};
    bool enabled = false;
};
} // namespace ready_pairing
