#pragma once
#include <cstdint>
#include <cstring>
#include <vector>
// Host stand-in for the panel: records every pixel written and how many.
struct Arduino_GFX {
    uint16_t fb[360*360] = {};
    long pixelsWritten = 0, writes = 0;
    int minY = 360, maxY = -1;
    void draw16bitRGBBitmap(int x, int y, uint16_t* p, int w, int h) {
        ++writes; pixelsWritten += long(w)*h;
        for (int r=0;r<h;++r) { std::memcpy(fb+(y+r)*360+x, p+r*w, w*2); }
        minY = y < minY ? y : minY; maxY = y+h-1 > maxY ? y+h-1 : maxY;
    }
    void resetStats() { pixelsWritten = writes = 0; minY = 360; maxY = -1; }
};
enum class ReadyLinkStatus { Searching, Connecting, Connected, Unavailable };
