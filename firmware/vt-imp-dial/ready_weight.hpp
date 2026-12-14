#pragma once

#include <cmath>
#include <cstddef>
#include <cstdio>

namespace ready_weight {
constexpr double kgPerLb = 0.45359237;
constexpr double minKg = 1.0;
constexpr double minLb = minKg / kgPerLb;
constexpr int maxLb = 220;

// The target is always an exact whole-pound selection or an exact half-kilogram
// selection. One signed NVS value records both its original grid and its value.
inline int pack(double pounds) {
    const int whole = static_cast<int>(std::lround(pounds));
    if (std::fabs(pounds - whole) < 1e-8) return whole;
    return -static_cast<int>(std::lround(pounds * kgPerLb * 2));
}

inline double restore(int stored, int legacyLb) {
    if (stored >= minLb && stored <= maxLb) return stored;
    if (stored <= -2 && stored >= -199) return -stored / (2.0 * kgPerLb);
    return legacyLb < minLb ? minLb : (legacyLb > maxLb ? maxLb : legacyLb);
}

// The two former minimum positions were 9 lb and exactly 4 kg (-8 half kg).
// Only interpret them as defaults when importing the previous storage version.
inline double migrateTarget(int oldGrid, int legacyLb) {
    if (oldGrid == 9 || oldGrid == -8) return minLb;
    if ((oldGrid >= 10 && oldGrid <= maxLb) || (oldGrid >= -199 && oldGrid <= -9))
        return restore(oldGrid, 0);
    return restore(0, legacyLb == 9 ? 0 : legacyLb);
}

inline const char* unit(bool metric) { return metric ? "kg" : "lb"; }

inline int tenths(double pounds, bool metric) {
    return static_cast<int>(std::lround(10 * pounds * (metric ? kgPerLb : 1.0)));
}

inline void formatTarget(char* text, std::size_t size, double pounds, bool metric) {
    const int value = tenths(pounds, metric);
    if (value % 10) std::snprintf(text, size, "%d.%d", value / 10, value % 10);
    else std::snprintf(text, size, "%d", value / 10);
}

inline void formatProgression(char* text, std::size_t size, int nativeKg, bool metric) {
    if (!nativeKg) std::snprintf(text, size, "Off");
    else if (metric) std::snprintf(text, size, "%+d kg", nativeKg);
    else {
        const int magnitude = static_cast<int>(std::lround(10 * std::abs(nativeKg) / kgPerLb));
        std::snprintf(text, size, "%c%d.%d lb", nativeKg < 0 ? '-' : '+', magnitude / 10, magnitude % 10);
    }
}
} // namespace ready_weight
