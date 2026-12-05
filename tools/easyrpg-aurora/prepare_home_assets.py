#!/usr/bin/env python3
"""Generate compact embedded startup art and the Zacharie Home Menu icon."""
from pathlib import Path
import argparse
from PIL import Image, ImageDraw, ImageFont, ImageOps, ImageEnhance

p = argparse.ArgumentParser()
p.add_argument("--face", type=Path, required=True)
p.add_argument("--banner", type=Path, required=True)
p.add_argument("--font", type=Path, required=True)
p.add_argument("--out", type=Path, required=True)
a = p.parse_args()
a.out.mkdir(parents=True, exist_ok=True)

face = Image.open(a.face).convert("RGBA")
bbox = face.getchannel("A").getbbox()
if bbox:
    face = face.crop(bbox)
side = min(face.size)
left = max(0, (face.width - side) // 2)
top = max(0, min(face.height - side, int((face.height - side) * .42)))
face = face.crop((left, top, left + side, top + side))
face = ImageOps.fit(face, (96, 96), method=Image.Resampling.LANCZOS, centering=(.5, .46))
face = ImageEnhance.Sharpness(face).enhance(1.35)
# AuroraOS AIC1 Home Menu icons are fixed at 32x32. Keep the high-detail
# 96x96 crop as an intermediate, then downsample once with LANCZOS.
icon = face.resize((32, 32), Image.Resampling.LANCZOS)
icon = ImageEnhance.Sharpness(icon).enhance(1.2)
icon.save(a.out / "OFF-home.png", optimize=True)

gif = Image.open(a.banner)
n = max(1, getattr(gif, "n_frames", 1))
gif.seek(min(n - 1, n // 3))
frame = ImageOps.fit(gif.convert("RGB"), (400, 240), method=Image.Resampling.LANCZOS)
font = None
size = None
for candidate in (12, 14, 16, 10, 8, 9, 11, 13, 15, 18, 20, 24, 32):
    try:
        font = ImageFont.truetype(str(a.font), candidate)
        size = candidate
        break
    except OSError:
        pass
if font is None:
    raise SystemExit("Profont.fon has no usable bitmap strike")
# Keep the supplied OFF banner artwork completely untouched. In particular,
# do not paint a title plate over the character portrait at the top edge.
px = frame.load()
vals = []
for y in range(240):
    for x in range(400):
        r, g, b = px[x, y]
        vals.append(((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3))
h = a.out / "off_preprocess_banner.h"
with h.open("w", encoding="ascii") as f:
    newline = chr(10)
    f.write(newline.join([
        "#pragma once",
        "#include <stdint.h>",
        "static const uint16_t OFF_PREP_BANNER_RGB565[400 * 240] = {",
        ""
    ]))
    for i in range(0, len(vals), 16):
        line = "  " + ", ".join(f"0x{v:04x}" for v in vals[i:i + 16]) + ","
        f.write(line + newline)
    f.write("};" + newline)
print(f"Embedded 400x240 RGB565 banner; Zacharie icon cropped at 96x96 and exported at 32x32; Profont {size}px")
