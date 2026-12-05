#!/usr/bin/env python3
"""Prepare the original OFF Home Menu icon and animated preprocessing banner."""
from pathlib import Path
import argparse
from PIL import Image, ImageDraw, ImageFont, ImageOps

parser = argparse.ArgumentParser()
parser.add_argument("--face", type=Path, required=True)
parser.add_argument("--banner", type=Path, required=True)
parser.add_argument("--font", type=Path, required=True)
parser.add_argument("--out", type=Path, required=True)
args = parser.parse_args()
args.out.mkdir(parents=True, exist_ok=True)

# The uploaded Zacharie WebP is the standalone frog-mask talking portrait.
face = Image.open(args.face).convert("RGBA")
face = ImageOps.fit(face, (32, 32), method=Image.Resampling.LANCZOS)
face.save(args.out / "OFF-home.png", optimize=True)

# Preserve the supplied animated battle banner as eight lightweight frames.
# The preparation label is rendered with the supplied original OFF font.
font = None
font_size = None
for candidate in (12, 14, 16, 10, 8, 9, 11, 13, 15, 18, 20, 24, 32):
    try:
        font = ImageFont.truetype(str(args.font), candidate)
        font_size = candidate
        break
    except OSError:
        continue
if font is None:
    raise SystemExit("Profont.fon has no usable bitmap strike in the supported size range")
gif = Image.open(args.banner)
frame_count = max(1, getattr(gif, "n_frames", 1))
indices = [round(i * (frame_count - 1) / 7) for i in range(8)]
for out_index, source_index in enumerate(indices):
    gif.seek(source_index)
    frame = ImageOps.fit(gif.convert("RGBA"), (400, 240),
                         method=Image.Resampling.LANCZOS)
    draw = ImageDraw.Draw(frame, "RGBA")
    draw.rounded_rectangle((7, 7, 151, 32), radius=3,
                           fill=(0, 0, 0, 210),
                           outline=(235, 235, 235, 230), width=1)
    draw.text((15, 12), "PREPARING OFF", font=font,
              fill=(0, 0, 0, 255))
    draw.text((14, 11), "PREPARING OFF", font=font,
              fill=(255, 255, 255, 255))
    frame.save(args.out / f"banner-{out_index}.png", optimize=True)

print(f"Prepared Zacharie icon and 8 OFF-font banner frames (Profont {font_size}px) from {frame_count} GIF frames")
