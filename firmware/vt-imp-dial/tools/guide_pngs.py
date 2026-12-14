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


def gif(frames, durations, path):
    """Round frames into a looping GIF with one shared palette."""
    rounded = [round_frame(f) for f in frames]
    bg = Image.new("RGB", rounded[0].size, (15, 17, 19))  # page background
    flat = []
    for r in rounded:
        b = bg.copy(); b.paste(r, (0, 0), r); flat.append(b)
    pal = flat[-1].quantize(colors=128, method=Image.Quantize.MEDIANCUT)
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
    durations = [int(x) for x in (src / f"{name}.txt").read_text().split()]
    gif(frames, durations, dst / f"{name[len('anim-'):]}.gif")
print(f"wrote {len(list(dst.glob('*.png')))} images to {dst}")
