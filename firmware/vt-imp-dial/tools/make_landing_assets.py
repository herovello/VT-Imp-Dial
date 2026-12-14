"""Regenerate landing_assets.hpp (RC37 power-on landing animation).

Inputs live in art/landing/:
  01-base.png               full 360 x 360 frame
  02-lightning-bright.png   same frame with the bright lightning
  03-wink.png               same frame with the wink
  05-grid-only.png          the synthwave floor grid (reference only)
  06-shine.png              the diagonal shine band (alpha)
  imp-dial-startup-2s.gif   the approved 2 s preview (80 frames, 25 ms average)

The firmware stores the base frame once and only the parts that change:
the lightning patch, the wink patch, a 4-bit mask of the IMP DIAL title for
the shine, a floor mask and per-row brightness changes for the moving grid.
The timeline (fade, two lightning flashes, shine sweep, wink, grid loop) was
measured from the preview GIF and is written into landing.hpp.

Run with Python 3 and Pillow + NumPy:  python3 tools/make_landing_assets.py
"""

from pathlib import Path

import numpy as np
from PIL import Image, ImageFilter

ROOT = Path(__file__).resolve().parents[1]
ART = ROOT / "art" / "landing"
SIDE = 360

LIGHTNING = (32, 10, 262, 90)   # x, y, w, h: every pixel that differs from the base
WINK = (231, 230, 38, 38)
GRID_TOP = 290
GRID_PHASES = 60                # the preview's grid loops every 60 frames (1.5 s)
GRID_FIRST_FRAME = 10           # first preview frame after the fade-in
SHINE_CENTER_X, SHINE_SLOPE, SHINE_HALF = 111, 0.3816, 23
SHINE_FIRST, SHINE_LAST, SHINE_START_DX, SHINE_STEP = 30, 46, -160, 20


def rgb(path):
    return np.asarray(Image.open(path).convert("RGB")).astype(np.int32)


def rgb565(a):
    a = a.astype(np.int32)
    return ((a[..., 0] >> 3) << 11) | ((a[..., 1] >> 2) << 5) | (a[..., 2] >> 3)


def fmt(name, values, cpp_type, digits, per_line=16):
    out = [f"alignas(4) constexpr {cpp_type} {name}[] = {{"]
    vals = [int(v) for v in values]
    for i in range(0, len(vals), per_line):
        chunk = vals[i:i + per_line]
        if digits:
            out.append("    " + ", ".join(f"0x{v & ((1 << (4 * digits)) - 1):0{digits}x}" for v in chunk) + ",")
        else:
            out.append("    " + ", ".join(str(v) for v in chunk) + ",")
    out.append("};")
    return "\n".join(out)


def pack4(values):
    """Row-major 4-bit values, two per byte, even x in the high nibble."""
    h, w = values.shape
    out = []
    for y in range(h):
        for x in range(0, w, 2):
            hi = int(values[y, x])
            lo = int(values[y, x + 1]) if x + 1 < w else 0
            out.append(hi << 4 | lo)
    return out


def bbox(mask):
    ys, xs = np.nonzero(mask)
    return int(xs.min()), int(ys.min()), int(xs.max() - xs.min() + 1), int(ys.max() - ys.min() + 1)


def main():
    base = rgb(ART / "01-base.png")
    bright = rgb(ART / "02-lightning-bright.png")
    wink = rgb(ART / "03-wink.png")
    shine = np.asarray(Image.open(ART / "06-shine.png")).astype(np.float64)[..., 3] / 255.0
    gif = Image.open(ART / "imp-dial-startup-2s.gif")
    frames = []
    for i in range(gif.n_frames):
        gif.seek(i)
        frames.append(np.asarray(gif.convert("RGB")).astype(np.float64))

    profile = shine[180, 180 - SHINE_HALF:180 + SHINE_HALF + 1]
    ys, xs = np.mgrid[0:SIDE, 0:SIDE]

    def band(dx):
        u = xs - (SHINE_CENTER_X + SHINE_SLOPE * ys) - dx
        idx = np.clip(np.round(u + SHINE_HALF).astype(int), 0, 2 * SHINE_HALF)
        return np.where(np.abs(u) <= SHINE_HALF, profile[idx], 0.0)

    # Title mask for the shine: how far toward white each pixel went while the
    # band crossed it in the preview, divided by the band's own strength.
    total = np.zeros((SIDE, SIDE))
    seen = np.zeros((SIDE, SIDE))
    b = base.astype(np.float64)
    for f in range(SHINE_FIRST, SHINE_LAST + 1):
        a = band(SHINE_START_DX + SHINE_STEP * (f - SHINE_FIRST))
        lift = np.clip((frames[f] - b).sum(2) / np.maximum(765 - b.sum(2), 1), 0, 1)
        sel = a > 0.6
        total[sel] += lift[sel] / a[sel]
        seen[sel] += 1
    mask = np.where(seen > 0, total / np.maximum(seen, 1), 0)
    mask[:, :] = np.where(mask >= 0.3, np.clip(mask, 0, 1), 0)
    mask[150:, :] = 0               # the title only; the imp itself never shines
    mask[:20, :] = 0
    m = Image.fromarray((mask * 255).astype(np.uint8)).filter(ImageFilter.MedianFilter(3))
    mask = np.asarray(m).astype(np.float64) / 255
    sx, sy, sw, sh = bbox(mask > 0)
    shine4 = np.round(mask[sy:sy + sh, sx:sx + sw] * 15).astype(int)

    # Moving floor grid: where the preview's floor changes over one loop, and
    # the average colour change of each floor row for each of the 60 phases.
    lifted = np.zeros((SIDE, SIDE))
    for f in range(GRID_FIRST_FRAME, GRID_FIRST_FRAME + GRID_PHASES):
        lifted = np.maximum(lifted, np.abs(frames[f] - b).sum(2))
    floor = lifted > 60
    floor[:GRID_TOP] = False
    # Close small gaps along each row so the moving lines stay continuous.
    for y in range(GRID_TOP, SIDE):
        row = floor[y]
        idx = np.nonzero(row)[0]
        for i in range(len(idx) - 1):
            if idx[i + 1] - idx[i] <= 4:
                row[idx[i]:idx[i + 1]] = True
    gx, gy, gw, gh = bbox(floor)
    deltas = np.zeros((GRID_PHASES, gh, 3), dtype=np.int32)
    for p in range(GRID_PHASES):
        d = frames[GRID_FIRST_FRAME + p] - b
        for r in range(gh):
            y = gy + r
            sel = floor[y]
            if sel.any():
                deltas[p, r] = np.clip(np.round(d[y][sel].mean(0)), -127, 127)
    floor_bits = []
    for y in range(gy, gy + gh):
        for x in range(gx, gx + gw, 8):
            byte = 0
            for k in range(8):
                if x + k < gx + gw and floor[y, x + k]:
                    byte |= 0x80 >> k
            floor_bits.append(byte)

    lx, ly, lw, lh = LIGHTNING
    wx, wy, ww, wh = WINK
    parts = [
        "// Generated by tools/make_landing_assets.py from art/landing/. Do not edit.\n"
        "#pragma once\n#include <cstdint>\n\nnamespace landing_art {\n",
        f"constexpr int side = {SIDE};",
        "// Native RGB565 words, row-major.",
        fmt("base", rgb565(base).ravel(), "uint16_t", 4),
        f"constexpr int lightningX = {lx}, lightningY = {ly}, lightningW = {lw}, lightningH = {lh};",
        fmt("lightning", rgb565(bright[ly:ly + lh, lx:lx + lw]).ravel(), "uint16_t", 4),
        f"constexpr int winkX = {wx}, winkY = {wy}, winkW = {ww}, winkH = {wh};",
        fmt("wink", rgb565(wink[wy:wy + wh, wx:wx + ww]).ravel(), "uint16_t", 4),
        "// IMP DIAL title: 4-bit shine strength, even x in the high nibble.",
        f"constexpr int shineX = {sx}, shineY = {sy}, shineW = {sw}, shineH = {sh};",
        fmt("shineMask", pack4(shine4), "uint8_t", 2),
        f"constexpr int shineCenterX = {SHINE_CENTER_X}, shineSlopePermille = {round(SHINE_SLOPE * 1000)}, shineHalf = {SHINE_HALF};",
        fmt("shineProfile", np.round(profile * 255).astype(int), "uint8_t", 2),
        f"constexpr int shineFirstFrame = {SHINE_FIRST}, shineLastFrame = {SHINE_LAST}, shineStartDx = {SHINE_START_DX}, shineStep = {SHINE_STEP};",
        "// Moving floor grid: 1-bit floor mask (MSB first) and signed RGB change per row and phase.",
        f"constexpr int gridX = {gx}, gridY = {gy}, gridW = {gw}, gridH = {gh}, gridPhases = {GRID_PHASES}, gridFirstFrame = {GRID_FIRST_FRAME};",
        fmt("floorMask", floor_bits, "uint8_t", 2),
        fmt("gridDelta", deltas.ravel(), "int8_t", 0, 24),
        'static_assert(sizeof(base) == side * side * 2, "base");\n'
        'static_assert(sizeof(lightning) == lightningW * lightningH * 2, "lightning");\n'
        'static_assert(sizeof(wink) == winkW * winkH * 2, "wink");\n'
        'static_assert(sizeof(shineMask) == (shineW + 1) / 2 * shineH, "shine");\n'
        'static_assert(sizeof(shineProfile) == 2 * shineHalf + 1, "profile");\n'
        'static_assert(sizeof(floorMask) == (gridW + 7) / 8 * gridH, "floor");\n'
        'static_assert(sizeof(gridDelta) == gridPhases * gridH * 3, "grid");\n'
        "}  // namespace landing_art\n",
    ]
    out = ROOT / "landing_assets.hpp"
    out.write_text("\n\n".join(parts), encoding="ascii")
    size = SIDE * SIDE * 2 + lw * lh * 2 + ww * wh * 2 + len(pack4(shine4)) + len(profile) + len(floor_bits) + deltas.size
    print(f"wrote {out.name}: {size} bytes of image data "
          f"(shine {sw}x{sh} at {sx},{sy}; grid {gw}x{gh} at {gx},{gy})")


if __name__ == "__main__":
    main()
