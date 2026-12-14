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


landing = []
for ppm in sorted(src.glob("*.ppm")):
    img = Image.open(ppm)
    if ppm.stem.startswith("landing-"):
        landing.append(img.convert("RGB"))
        continue
    round_frame(img).save(dst / f"{ppm.stem}.png")
if landing:
    frames = [round_frame(f).convert("RGB") for f in landing]
    # 80 frames over about 2 s on the dial; hold the last frame.
    frames[0].save(dst / "landing.gif", save_all=True, append_images=frames[1:],
                   duration=[25] * (len(frames) - 1) + [1500], loop=0, disposal=2)
    round_frame(landing[-1]).save(dst / "landing.png")
print(f"wrote {len(list(dst.glob('*.png')))} images to {dst}")
