#pragma once

#include <cstddef>
#include <cstdint>

namespace vitruvian {

struct CablePositions {
    int leftMm;
    int rightMm;
};

// The two single-cable trials validated this layout for 26-byte monitor frames.
inline bool decodeCablePositions(const uint8_t* frame, std::size_t size, CablePositions& positions) {
    if (frame == nullptr || size != 26) return false;
    const auto signedWord = [](const uint8_t* bytes) -> int {
        const int32_t word = bytes[0] + 256L * bytes[1];
        return static_cast<int>(word < 32768 ? word : word - 65536);
    };
    positions = {signedWord(frame + 4), signedWord(frame + 10)};
    return true;
}

}  // namespace vitruvian
