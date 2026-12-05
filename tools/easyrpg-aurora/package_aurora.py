#!/usr/bin/env python3
from pathlib import Path
import struct
import subprocess
import sys
from PIL import Image, ImageEnhance

elf = Path(sys.argv[1])
out = Path(sys.argv[2])
objcopy = sys.argv[3]
icon_source = Path(sys.argv[4])
payload = out.with_suffix(".payload")
subprocess.run([objcopy, "-O", "binary", str(elf), str(payload)], check=True)
data = payload.read_bytes()

# The uploaded standalone Zacharie frog-mask talking portrait is the
# requested Home Menu artwork. Composite any transparency over neutral gray.
portrait = Image.open(icon_source).convert("RGBA")
if portrait.width != portrait.height:
    side = min(portrait.size)
    left = (portrait.width - side) // 2
    top = (portrait.height - side) // 2
    portrait = portrait.crop((left, top, left + side, top + side))
background = Image.new("RGBA", portrait.size, (128, 128, 128, 255))
background.alpha_composite(portrait)
icon_image = background.convert("RGB").resize((32, 32), Image.Resampling.LANCZOS)
icon_image = ImageEnhance.Sharpness(icon_image).enhance(1.2)

# AuroraOS AIC1: 8-byte header followed by 32x32 little-endian RGB565.
icon = bytearray((65, 73, 67, 49, 0, 0, 0, 0))
for red, green, blue in icon_image.getdata():
    value = ((red >> 3) << 11) | ((green >> 2) << 5) | (blue >> 3)
    icon.extend(struct.pack("<H", value))
if len(icon) != 2056:
    raise SystemExit(f"Invalid OFF colour icon size: {len(icon)}")

header = struct.pack("<4sIIIIIIII", b"AURC", 36, len(data),
                     0x22000000, 0x22000000, 0, 0, 0, 0)
out.write_bytes(header + data + icon)
print(f"Built DIY AuroraOS app: {out} ({out.stat().st_size:,} bytes; game data remains on SD)")
