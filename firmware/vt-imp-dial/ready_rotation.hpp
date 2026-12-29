#pragma once

#include <cstdint>

// Screen rotation in clockwise quarter turns (0-3), the same numbering as
// Arduino_GFX::setRotation. The LCD controller rotates the picture as pixels
// arrive, so drawing costs the same at every setting. The touch controller
// always reports native panel coordinates; these helpers turn them to match.
namespace ready_rotation {

constexpr int side = 360;

struct Point { int x, y; };

inline int valid(int turns) { return turns >= 0 && turns <= 3 ? turns : 0; }

inline const char* name(int turns) {
    static const char* names[] = {"Normal", "Turned right", "Upside down", "Turned left"};
    return names[valid(turns)];
}

// Native panel position to the position in the picture the user sees.
inline Point toPicture(int turns, int x, int y) {
    switch (turns) {
        case 1: return {y, side - 1 - x};
        case 2: return {side - 1 - x, side - 1 - y};
        case 3: return {side - 1 - y, x};
        default: return {x, y};
    }
}

// Directions are numbered clockwise: 0 up, 1 right, 2 down, 3 left.
inline int turnDirection(int turns, int direction) { return (direction - turns) & 3; }

}  // namespace ready_rotation
