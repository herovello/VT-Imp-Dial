"""Turn guide_shots.cpp output (guide-out/*.ppm) into round PNGs for the guide.

Usage: python3 tools/guide_pngs.py <guide-out folder> <destination folder>
The dial's glass is round, so each square frame is masked to a circle with a
thin dark bezel. Landing frames are also combined into landing.gif.
"""
import sys
from pathlib import Path
from PIL import Image, ImageDraw

src, dst = Path(sys.argv[1]), Path(sys.argv[2])
dst.mkdir(parents=True, exist_ok=True)
S = 2  # supersample the mask edge
mask = Image.new("L", (360 * S, 360 * S), 0)
ImageDraw.Draw(mask).ellipse((0, 0, 360 * S - 1, 360 * S - 1), fill=255)
mask = mask.resize((360, 360), Image.LANCZOS)
pad = 14


def round_frame(img):
    out = Image.new("RGBA", (360 + 2 * pad, 360 + 2 * pad), (0, 0, 0, 0))
    ring = Image.new("L", out.size, 0)
    ImageDraw.Draw(ring).ellipse((0, 0, out.size[0] - 1, out.size[1] - 1), fill=255)
    bezel = Image.new("RGBA", out.size, (38, 40, 44, 255))
    out.paste(bezel, (0, 0), ring)
    out.paste(img.convert("RGB"), (pad, pad), mask)
    return out


import math

ACCENT = (54, 195, 230, 255)


def arrow(d, a, b, color, width=7, head=16):
    d.line([a, b], fill=color, width=width)
    ang = math.atan2(b[1] - a[1], b[0] - a[0])
    for side in (-0.5, 0.5):
        tip = (b[0] - head * math.cos(ang + side), b[1] - head * math.sin(ang + side))
        d.line([b, tip], fill=color, width=width)


def _font():
    from PIL import ImageFont
    for f in ["/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf", "/Library/Fonts/Arial Bold.ttf"]:
        if Path(f).exists():
            return ImageFont.truetype(f, 16)
    return ImageFont.load_default()


def gesture(img, note):
    """Draw the finger or knob gesture for a frame (guide annotation only)."""
    if not note:
        return img
    layer = Image.new("RGBA", img.size, (0, 0, 0, 0))
    d = ImageDraw.Draw(layer)
    c = img.size[0] / 2
    white = (255, 255, 255, 200)
    if note.startswith("hold:"):
        _, x, y = note.split(":")
        x, y = int(x) + pad, int(y) + pad
        for rr, w in ((40, 4), (28, 5)):
            d.ellipse((x - rr, y - rr, x + rr, y + rr), outline=white, width=w)
        d.ellipse((x - 12, y - 12, x + 12, y + 12), fill=(255, 255, 255, 170))
        d.text((x - 62, y), "hold", fill=white, anchor="mm", font=_font())
    elif note.startswith("tap:"):
        _, x, y = note.split(":")
        x, y = int(x) + pad, int(y) + pad
        d.ellipse((x - 26, y - 26, x + 26, y + 26), outline=white, width=5)
        d.ellipse((x - 11, y - 11, x + 11, y + 11), fill=(255, 255, 255, 150))
    elif note.startswith("swipe-"):
        way = note[6:]
        v = {"up": (0, -1), "down": (0, 1), "left": (-1, 0), "right": (1, 0)}[way]
        a = (c - v[0] * 70, c - v[1] * 70)
        b = (c + v[0] * 70, c + v[1] * 70)
        d.ellipse((a[0] - 20, a[1] - 20, a[0] + 20, a[1] + 20), fill=(255, 255, 255, 150))
        arrow(d, a, b, white, width=8, head=22)
    elif note.startswith("turn-"):
        cw = note.startswith("turn-cw")
        fast = note.endswith("fast")
        r = c - 6  # on the bezel
        box = (c - r, c - r, c + r, c + r)
        start, end = (-60, 0) if cw else (-120, -180)
        lo, hi = min(start, end), max(start, end)
        d.arc(box, lo, hi, fill=ACCENT, width=9)
        tips = [end] + ([end - 18 if cw else end + 18] if fast else [])
        for t in tips:
            ang = math.radians(t)
            tip = (c + r * math.cos(ang), c + r * math.sin(ang))
            tang = ang + (math.pi / 2 if cw else -math.pi / 2)
            for side in (-0.55, 0.55):
                q = (tip[0] - 20 * math.cos(tang + side), tip[1] - 20 * math.sin(tang + side))
                d.line([tip, q], fill=ACCENT, width=8)
    return Image.alpha_composite(img, layer)


def gif(frames, notes, durations, path):
    """Round frames into a looping GIF with one shared palette."""
    rounded = [gesture(round_frame(f), n) for f, n in zip(frames, notes)]
    bg = Image.new("RGB", rounded[0].size, (15, 17, 19))  # page background
    flat = []
    for r in rounded:
        b = bg.copy(); b.paste(r, (0, 0), r); flat.append(b)
    # One palette from every frame, so gesture colours and all screens keep their colours.
    w, h = flat[0].size
    sheet = Image.new("RGB", (w, h * len(flat)))
    for i, f in enumerate(flat):
        sheet.paste(f, (0, i * h))
    pal = sheet.quantize(colors=192, method=Image.Quantize.MEDIANCUT)
    q = [f.quantize(palette=pal, dither=Image.Dither.NONE) for f in flat]
    q[0].save(path, save_all=True, append_images=q[1:], duration=durations, loop=0, optimize=False)


anims = {}
landing = []
for ppm in sorted(src.glob("*.ppm")):
    img = Image.open(ppm)
    if ppm.stem.startswith("anim-"):
        anims.setdefault(ppm.stem.rsplit("-", 1)[0], []).append(img.convert("RGB"))
        continue
    if ppm.stem.startswith("landing-"):
        landing.append(img.convert("RGB"))
        continue
    round_frame(img).save(dst / f"{ppm.stem}.png")
if landing:
    round_frame(landing[-1]).save(dst / "landing.png")
for name, frames in anims.items():
    rows = [line.split(" ", 1) for line in (src / f"{name}.txt").read_text().splitlines()]
    durations = [int(r[0]) for r in rows]
    notes = [r[1].strip() if len(r) > 1 else "" for r in rows]
    gif(frames, notes, durations, dst / f"{name[len('anim-'):]}.gif")
print(f"wrote {len(list(dst.glob('*.png')))} images to {dst}")
