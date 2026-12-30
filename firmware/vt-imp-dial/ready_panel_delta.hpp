#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <new>
#include "ready_tilt.hpp"
#ifdef ARDUINO_ARCH_ESP32
#include <esp_heap_caps.h>
#endif

namespace ready_panel_delta {

// A pixel-exact shadow in external RAM reduces LCD traffic when switching
// between Home and the clocks, and when a control or number changes.
constexpr int side = 360, tileWidth = 20, tileHeight = 12;
constexpr int columns = side / tileWidth, bands = side / tileHeight;
static_assert(side % tileWidth == 0 && side % tileHeight == 0);

struct Bounds {
    uint8_t x0 = tileWidth, x1 = 0, y0 = tileHeight, y1 = 0;
};
static Bounds dirty[bands][columns];
static int leftDirty=side,rightDirty=0,topDirty=side,bottomDirty=0;
static uint16_t* shadow = nullptr;
static bool triedAllocation = false, valid = false, capture = false, compare = false;

inline void prepare(bool retain, bool clockInteraction) {
    if (retain && !triedAllocation) {
        triedAllocation = true;
#ifdef ARDUINO_ARCH_ESP32
        shadow = static_cast<uint16_t*>(heap_caps_malloc(side * side * sizeof(uint16_t),
                                                         MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
#else
        shadow = new (std::nothrow) uint16_t[side * side];
#endif
    }
    capture = retain && shadow;
    if (!capture) valid = false;
    compare = capture && valid && clockInteraction;
}

// The streaming fallback requires no shadow. A full direct repaint is also
// used to seed the shadow after display initialization or an unrelated page.
inline void writeStripe(Arduino_GFX& lcd, int x, int y, int w, int h, uint16_t* pixels) {
    for (int dy = 0; capture && dy < h; ++dy) {
        const int row = y + dy;
        uint16_t* saved = shadow + row * side + x;
        const uint16_t* src = pixels + dy * w;
        if (compare) {
            if (std::memcmp(saved, src, w * sizeof(*src)) == 0) continue;
            for (int p = 0; p < w;) {
                const int col = x + p;
                const int n = std::min(w - p, tileWidth - col % tileWidth);
                if (std::memcmp(saved+p, src+p, n * sizeof(*src)) != 0) {
                    int start = p, end = p + n;
                    while (saved[start] == src[start]) ++start;
                    while (saved[end-1] == src[end-1]) --end;
                    auto& b = dirty[row/tileHeight][col/tileWidth];
                    const int left = col % tileWidth + start-p;
                    b.x0 = std::min<int>(b.x0,left);
                    b.x1 = std::max<int>(b.x1,left+end-start);
                    b.y0 = std::min<int>(b.y0,row % tileHeight);
                    b.y1 = std::max<int>(b.y1,row % tileHeight+1);
                    leftDirty=std::min(leftDirty,x+start); rightDirty=std::max(rightDirty,x+end);
                    topDirty=std::min(topDirty,row); bottomDirty=std::max(bottomDirty,row+1);
                    std::memcpy(saved+start, src+start, (end-start) * sizeof(*src));
                }
                p += n;
            }
        } else std::memcpy(saved,src,w * sizeof(*src));
    }
    if (!compare) ready_tilt::write(lcd,x,y,pixels,w,h);
}

struct Window {
    int left,right,top,bottom;
    int nextTile;
    int area() const { return (right-left)*(bottom-top); }
};

inline Window tileRun(int band, int tile) {
    const auto first=dirty[band][tile];
    Window w{tile*tileWidth+first.x0,tile*tileWidth+first.x1,first.y0,first.y1,tile+1};
    while (w.nextTile<columns) {
        const auto next=dirty[band][w.nextTile];
        if (!next.x1 || w.nextTile*tileWidth+next.x0-w.right>12) break;
        w.top=std::min<int>(w.top,next.y0); w.bottom=std::max<int>(w.bottom,next.y1);
        w.right=w.nextTile*tileWidth+next.x1;
        ++w.nextTile;
    }
    w.top+=band*tileHeight;
    w.bottom+=band*tileHeight;
    return w;
}

inline void transmit(Arduino_GFX& lcd, uint16_t* buffer, int capacity, int left, int top, int right, int bottom) {
    const int width=right-left;
    for (int y=top; y<bottom;) {
        const int h=std::min(capacity/width,bottom-y);
        for (int row=0; row<h; ++row)
            std::memcpy(buffer+row*width,shadow+(y+row)*side+left,width*sizeof(*buffer));
        ready_tilt::write(lcd,left,y,buffer,width,h);
        y+=h;
    }
}

// Merge nearby changes, including vertically adjacent digit strokes. A few
// unchanged pixels cost less than opening another LCD address window.
inline void flush(Arduino_GFX& lcd, uint16_t* buffer, int capacity, int priorityY) {
    if (!compare || !rightDirty) return;
    const int firstRow=topDirty/tileHeight, lastRow=(bottomDirty-1)/tileHeight;
    const int firstCol=leftDirty/tileWidth, lastCol=(rightDirty-1)/tileWidth;
    const int rows=lastRow-firstRow+1;
    const int priority=std::clamp(priorityY/tileHeight,firstRow,lastRow)-firstRow;
    // A turn that changes one digit needs at most two bursts. Subdividing
    // its strokes opens extra windows without changing the response the user sees.
    if (rightDirty-leftDirty<=85 && topDirty>=110 && bottomDirty<=202) {
        transmit(lcd,buffer,capacity,leftDirty,topDirty,rightDirty,bottomDirty);
        for (int b=firstRow;b<=lastRow;++b)
            std::fill(dirty[b]+firstCol,dirty[b]+lastCol+1,Bounds{});
    } else {
        for (int i=0; i<rows; ++i) {
            const int band=firstRow+(priority+i)%rows;
            for (int tile=firstCol; tile<=lastCol;) {
                if (!dirty[band][tile].x1) { ++tile; continue; }
                Window w=tileRun(band,tile);
                std::fill(dirty[band]+tile,dirty[band]+w.nextTile,Bounds{});
                tile=w.nextTile;
                for (int b=band+1;b<=lastRow;++b) {
                    int t=std::max(0,w.left/tileWidth-1);
                    while (t<columns && !dirty[b][t].x1) ++t;
                    if (t>=columns || t*tileWidth>=w.right+tileWidth) break;
                    const auto next=tileRun(b,t);
                    const Window combined{std::min(w.left,next.left),std::max(w.right,next.right),
                                          w.top,next.bottom,w.nextTile};
                    // Keep extra blank space below the cost of another short bus write.
                    if (combined.area()>3*capacity || combined.area()>w.area()+next.area()+500) break;
                    w=combined;
                    std::fill(dirty[b]+t,dirty[b]+next.nextTile,Bounds{});
                }
                transmit(lcd,buffer,capacity,w.left,w.top,w.right,w.bottom);
            }
        }
    }
    leftDirty=topDirty=side;
    rightDirty=bottomDirty=0;
}
} // namespace ready_panel_delta
