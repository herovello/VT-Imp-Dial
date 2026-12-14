#pragma once

#include "ready_pairing.hpp"
#include <cstdint>
#include <cstdio>
#include <cstring>

namespace ready_fault {

// Project Phoenix 86dff642: BleConstants.kt and ProtocolParser.parseDiagnosticPacket.
// The first 18 bytes contain uptime, four little-endian fault words and six
// temperatures. Only the fault words belong in this last-fault record.
constexpr char characteristic[] = "5fa538ec-d041-42f6-bbd6-c30d475387b7";
constexpr char storageKey[] = "last-fault-v1";

struct Record {
    char trainer[ready_pairing::nameSize]{};
    uint16_t words[4]{};
    bool present() const { return words[0] || words[1] || words[2] || words[3]; }
    bool matches(const Record& other) const {
        return !std::strcmp(trainer, other.trainer) && !std::memcmp(words, other.words, sizeof(words));
    }
};

inline bool readFault(const uint8_t* data, size_t length, Record& out) {
    if (!data || length < 18) return false;
    Record parsed;
    for (unsigned i = 0; i < 4; ++i)
        parsed.words[i] = uint16_t(data[4 + 2*i]) | uint16_t(data[5 + 2*i]) << 8;
    if (!parsed.present()) return false;
    out = parsed;
    return true;
}

// Single NVS value, so an interrupted replacement cannot mix trainers and codes.
constexpr size_t storageSize = 19 + ready_pairing::nameSize;
inline void encode(const Record& fault, char (&result)[storageSize]) {
    std::snprintf(result, sizeof(result), "1:%04X%04X%04X%04X:%s",
        unsigned(fault.words[0]), unsigned(fault.words[1]), unsigned(fault.words[2]),
        unsigned(fault.words[3]), fault.trainer);
}
inline bool restore(const char* saved, Record& out) {
    if (!saved || std::strlen(saved) <= 19 || saved[0] != '1' || saved[1] != ':' ||
        saved[18] != ':' || !ready_pairing::validName(saved + 19)) return false;
    Record result;
    for (size_t i = 0; i < 16; ++i) {
        const char c = saved[2+i];
        int nibble;
        if (c >= '0' && c <= '9') nibble = c-'0';
        else if (c >= 'A' && c <= 'F') nibble = c-'A'+10;
        else return false;
        result.words[i/4] = uint16_t((result.words[i/4] << 4) | nibble);
    }
    if (!result.present()) return false;
    ready_pairing::copyName(result.trainer, saved + 19);
    out = result;
    return true;
}
// RC35: labels and temperatures as Project Phoenix 0549a7b5 decodes them
// (DiagnosticFaultDecoder.kt, ProtocolParser.parseDiagnosticPacket).
// Word 0 controller, 1 other, 2 motor A, 3 motor B. Bytes 12..17 are six
// unsigned temperature readings, 18..19 two optional more.
inline const char* category(int word) {
    static const char* names[] = {"Controller", "Other", "Motor A", "Motor B"};
    return word >= 0 && word < 4 ? names[word] : "";
}
inline const char* flagLabel(int word, int bit) {
    static const char* controller[] = {"Communication lost", "Initialisation failure", "Controller restarted",
                                       "RX message failure", "TX message failure", "Firmware update failure",
                                       "Over-temperature"};
    static const char* motor[] = {"Hardware overcurrent", "Software overcurrent", "Overvoltage", "Undervoltage",
                                  "Power module temperature", "Gate driver fault", "Board temperature", "Kill switch",
                                  "Alignment fault", "Encoder fault", "Hardware/firmware mismatch", "EEPROM fault",
                                  "Motor over-temperature"};
    if (word == 0) return bit < 7 ? controller[bit] : nullptr;
    if (word >= 2) return bit < 13 ? motor[bit] : nullptr;
    return nullptr;
}
// "Overvoltage" or "Overvoltage +2" for the first known flag; "Other"/"Unknown".
inline void label(int word, uint16_t code, char* out, size_t size) {
    if (!code) { std::snprintf(out, size, "None"); return; }
    if (word == 1) { std::snprintf(out, size, "Other"); return; }
    const char* first = nullptr; int more = 0;
    for (int bit = 0; bit < 16; ++bit) {
        if (!(code & (1u << bit))) continue;
        const char* name = flagLabel(word, bit);
        if (!name) continue;
        if (!first) first = name; else ++more;
    }
    if (!first) std::snprintf(out, size, "Unknown");
    else if (more) std::snprintf(out, size, "%s +%d", first, more);
    else std::snprintf(out, size, "%s", first);
}

struct Temperatures {
    uint8_t value[8]{};
    uint8_t count = 0;
};
inline bool readTemperatures(const uint8_t* data, size_t length, Temperatures& out) {
    if (!data || length < 18) return false;
    Temperatures t;
    for (int i = 0; i < 6; ++i) t.value[i] = data[12 + i];
    t.count = 6;
    // Phoenix: two more unless what follows byte 18 is exactly a warning
    // word, a crash block, or both.
    const size_t rest = length - 18;
    if (rest >= 2 && rest != 4 && rest != 52 && rest != 56) {
        t.value[6] = data[18]; t.value[7] = data[19]; t.count = 8;
    }
    out = t;
    return true;
}
}  // namespace ready_fault
