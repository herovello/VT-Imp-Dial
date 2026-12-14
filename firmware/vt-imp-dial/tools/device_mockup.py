"""Start-up animation playing on a drawn render of the knob (no product photo).

Draws the Waveshare knob straight on: blue bezel (a sliver of the ribbed side and
black back ring shows below), black glass, with the start-up animation mapped onto the screen.

Usage: python3 tools/device_mockup.py <guide-out folder> <out.gif> [still.png]
Uses the landing-NN.ppm frames written by tools/host-checks/guide_shots.cpp.
"""
import math
import sys
from pathlib import Path

import numpy as np
from PIL import Image, ImageChops, ImageDraw, ImageFilter

src, out = Path(sys.argv[1]), Path(sys.argv[2])
still = Path(sys.argv[3]) if len(sys.argv) > 3 else None

W, H = 580, 600
BG = (15, 17, 19)
CX, CY = 290, 284          # centre of the front face
SQ = 1.0                   # horizontal squash (1 = straight on)
R_OUT, R_BEZEL, R_SCREEN = 236, 200, 174
DEPTH, LIFT = 0, 22        # how far the body shows behind the face (right, down)
BLACK_SHARE = 0.38         # back part of the body is black
S = 2                      # supersampling


def ell(cx, cy, r):
    return ((cx - r * SQ) * S, (cy - r) * S, (cx + r * SQ) * S, (cy + r) * S)


def gradient_mask(size, angle_deg, lo, hi):
    """L-mode linear gradient across the image, lo->hi along angle."""
    w, h = size
    y, x = np.mgrid[0:h, 0:w].astype(np.float32)
    a = math.radians(angle_deg)
    p = x * math.cos(a) + y * math.sin(a)
    p = (p - p.min()) / (p.max() - p.min())
    return Image.fromarray((lo + (hi - lo) * p).astype(np.uint8))


def device():
    size = (W * S, H * S)
    img = Image.new("RGB", size, BG)
    # Shadow on the "table".
    sh = Image.new("L", (W // 4, H // 4), 0)
    ImageDraw.Draw(sh).ellipse(((CX - 220) / 4, (CY + 230) / 4, (CX + DEPTH + 220) / 4, (CY + 290) / 4), fill=170)
    sh = sh.filter(ImageFilter.GaussianBlur(6)).resize(size, Image.BILINEAR)
    img.paste((0, 0, 0), (0, 0), sh)

    # Body: stacked faces from back to front.
    body = Image.new("L", size, 0)
    blue_part = Image.new("L", size, 0)
    steps = max(abs(DEPTH), abs(LIFT)) * S
    for i in range(steps, -1, -1):
        t = i / steps
        box = ell(CX + DEPTH * t, CY + LIFT * t, R_OUT)
        ImageDraw.Draw(body).ellipse(box, fill=255)
        if t <= 1 - BLACK_SHARE:
            ImageDraw.Draw(blue_part).ellipse(box, fill=255)
    front = Image.new("L", size, 0)
    ImageDraw.Draw(front).ellipse(ell(CX, CY, R_OUT), fill=255)
    side = ImageChops.subtract(body, front)
    side_blue = ImageChops.multiply(side, blue_part)
    side_black = ImageChops.subtract(side, side_blue)

    # Blue side band with diagonal ribs, darker towards the bottom.
    blue = Image.new("RGB", size, (46, 110, 230))
    ribs = Image.new("L", size, 0)
    rd = ImageDraw.Draw(ribs)
    for k in range(-H * S, (W + H) * S, 26 * S):
        rd.line([(k, 0), (k + int(H * S * 0.55), H * S)], fill=255, width=9 * S)
    ribs = ribs.filter(ImageFilter.GaussianBlur(4 * S))
    blue.paste((24, 62, 160), (0, 0), ImageChops.multiply(ribs, side_blue))
    img.paste(blue, (0, 0), side_blue)
    img.paste((34, 37, 42), (0, 0), side_black)
    shade = ImageChops.multiply(gradient_mask(size, 70, 0, 110), side)
    img.paste((0, 0, 0), (0, 0), shade)
    lit = ImageChops.multiply(gradient_mask(size, 250, 0, 90), side_blue)
    img.paste((120, 170, 255), (0, 0), lit)
    # Seam between blue and black.
    seam = Image.new("L", size, 0)
    t = 1 - BLACK_SHARE
    ImageDraw.Draw(seam).ellipse(ell(CX + DEPTH * t, CY + LIFT * t, R_OUT), outline=255, width=2 * S)
    img.paste((8, 9, 10), (0, 0), ImageChops.multiply(seam, side))

    edge = ImageChops.subtract(body, body.filter(ImageFilter.MinFilter(5)))
    img.paste((70, 76, 86), (0, 0), ImageChops.multiply(edge, side_black))

    # Front blue ring: lit from the top left, with a bright rim.
    ring = Image.new("L", size, 0)
    ImageDraw.Draw(ring).ellipse(ell(CX, CY, R_OUT), fill=255)
    ImageDraw.Draw(ring).ellipse(ell(CX, CY, R_BEZEL), fill=0)
    face = Image.new("RGB", size, (44, 108, 232))
    face.paste((140, 185, 255), (0, 0), gradient_mask(size, 60, 120, 0))
    face.paste((12, 40, 120), (0, 0), gradient_mask(size, 60, 0, 120))
    img.paste(face, (0, 0), ring)
    d = ImageDraw.Draw(img)
    d.ellipse(ell(CX, CY, R_OUT), outline=(150, 190, 255), width=2 * S)
    d.ellipse(ell(CX, CY, R_BEZEL + 3), outline=(22, 60, 160), width=3 * S)
    # Black bezel around the glass.
    d.ellipse(ell(CX, CY, R_BEZEL), fill=(8, 9, 10))
    d.ellipse(ell(CX, CY, R_BEZEL - 1), outline=(40, 43, 48), width=S)
    return img.resize((W, H), Image.LANCZOS)


base = device()
sw, sh_ = int(round(R_SCREEN * 2 * SQ)), R_SCREEN * 2
mask = Image.new("L", (sw * 4, sh_ * 4), 0)
ImageDraw.Draw(mask).ellipse((0, 0, sw * 4 - 1, sh_ * 4 - 1), fill=255)
mask = mask.resize((sw, sh_), Image.LANCZOS)
glare = Image.new("RGBA", (sw, sh_), (0, 0, 0, 0))
ImageDraw.Draw(glare).ellipse((-sw * 0.5, -sh_ * 0.75, sw * 0.85, sh_ * 0.42), fill=(255, 255, 255, 20))
glare.putalpha(ImageChops.multiply(glare.getchannel("A"), mask))
pos = (int(CX - sw / 2), CY - R_SCREEN)

frames = sorted(src.glob("landing-*.ppm"))[::2]
imgs = []
for f in frames:
    frame = base.copy().convert("RGBA")
    screen = Image.open(f).convert("RGB").resize((sw, sh_), Image.LANCZOS)
    frame.paste(screen, pos, mask)
    frame.alpha_composite(glare, pos)
    imgs.append(frame.convert("RGB"))
if still:
    imgs[-1].save(still)
sheet = Image.new("RGB", (W, H * len(imgs)))
for i, im in enumerate(imgs):
    sheet.paste(im, (0, i * H))
pal = sheet.quantize(colors=255, method=Image.Quantize.MEDIANCUT)
q = [im.quantize(palette=pal, dither=Image.Dither.NONE) for im in imgs]
durations = [50] * (len(q) - 1) + [1800]
q[0].save(out, save_all=True, append_images=q[1:], duration=durations, loop=0)
print(out, len(q), "frames", out.stat().st_size // 1024, "KB")
