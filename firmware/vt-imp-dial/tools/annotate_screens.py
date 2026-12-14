"""Numbered callouts for the guide's screen reference.

Usage: python3 tools/annotate_screens.py <screens folder> <destination folder>
Reads the round PNGs made by guide_pngs.py and writes <name>-labelled.png:
the dial in the middle, numbered markers in the margins, and a thin line to
each element. Points are (x, y, side) on the 360x360 screen.
"""
import sys
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont

PAD, MARGIN, S = 14, 54, 2
MARKS = {
    "ready": [(195, 48, "R"), (272, 66, "R"), (75, 97, "L"), (292, 97, "R"), (112, 170, "L"),
              (130, 236, "L"), (124, 260, "L"), (62, 292, "L"), (306, 229, "R"), (196, 316, "R")],
    "set-warmup-2": [(112, 161, "L"), (232, 232, "R")],
    "set-working-4": [(75, 97, "L"), (292, 97, "R"), (152, 161, "L"), (74, 234, "L"), (226, 290, "R"),
                      (344, 150, "R"), (18, 180, "L")],
    "set-working-pending-5": [(212, 161, "R")],
    "summary": [(102, 80, "L"), (228, 101, "R"), (140, 158, "L"), (230, 210, "R"), (54, 230, "L"),
                (292, 248, "R"), (76, 267, "L"), (218, 311, "R"), (344, 150, "R")],
    "timer": [(62, 158, "L"), (82, 230, "L"), (216, 290, "R"), (344, 150, "R"), (306, 230, "R")],
    "stopwatch": [(60, 158, "L"), (84, 236, "L"), (300, 290, "R"), (344, 150, "R")],
}

src, dst = Path(sys.argv[1]), Path(sys.argv[2])
dst.mkdir(parents=True, exist_ok=True)
font = ImageFont.load_default()
for f in ["/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf", "/Library/Fonts/Arial Bold.ttf"]:
    if Path(f).exists():
        font = ImageFont.truetype(f, 14 * S)
        break
AMBER, INK = (242, 184, 75, 255), (20, 20, 20, 255)
for name, marks in MARKS.items():
    dial = Image.open(src / f"{name}.png").convert("RGBA")
    W, H = dial.width + 2 * MARGIN, dial.height
    canvas = Image.new("RGBA", (W * S, H * S), (0, 0, 0, 0))
    canvas.paste(dial.resize((dial.width * S, dial.height * S), Image.LANCZOS), (MARGIN * S, 0))
    d = ImageDraw.Draw(canvas)
    r = 12 * S
    used = {"L": [], "R": []}
    for i, (x, y, side) in enumerate(marks, 1):
        my = y + PAD
        while any(abs(my - u) < 27 for u in used[side]):
            my += 27
        used[side].append(my)
        mx = MARGIN / 2 if side == "L" else W - MARGIN / 2
        px, py = x + PAD + MARGIN, y + PAD
        d.line([(mx * S, my * S), (px * S, py * S)], fill=AMBER, width=2 * S)
        d.ellipse(((px - 3) * S, (py - 3) * S, (px + 3) * S, (py + 3) * S), fill=AMBER)
        d.ellipse((mx * S - r, my * S - r, mx * S + r, my * S + r), fill=AMBER)
        d.text((mx * S, my * S), str(i), fill=INK, font=font, anchor="mm")
    canvas.resize((W, H), Image.LANCZOS).save(dst / f"{name}-labelled.png")
print("labelled", len(MARKS), "screens")
