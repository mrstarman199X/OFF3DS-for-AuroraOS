#!/usr/bin/env python3
from pathlib import Path
import struct
import subprocess
import sys
from PIL import Image

elf = Path(sys.argv[1])
out = Path(sys.argv[2])
objcopy = sys.argv[3]
icon_source = Path(sys.argv[4])
game_payload = Path(sys.argv[5])
payload = out.with_suffix(".payload")
subprocess.run([objcopy, "-O", "binary", str(elf), str(payload)], check=True)
data = payload.read_bytes()

# OFF's requested Home Menu artwork: the frog-mask portrait in the lower-right
# cell of FaceSet/le batteur2.png, on the requested neutral gray background.
sheet = Image.open(icon_source).convert("P")
if sheet.size != (192, 192):
    raise SystemExit(f"Unexpected OFF face sheet dimensions: {sheet.size}")
crop = sheet.crop((144, 48, 192, 96)).convert("RGBA")
pixels = crop.load()
for y in range(48):
    for x in range(48):
        if sheet.getpixel((144 + x, 48 + y)) == 0:
            pixels[x, y] = (128, 128, 128, 255)
icon_image = crop.convert("RGB").resize((32, 32), Image.Resampling.NEAREST)

# AuroraOS AIC1: 8-byte header followed by 32x32 little-endian RGB565.
icon = bytearray((65, 73, 67, 49, 0, 0, 0, 0))
for red, green, blue in icon_image.getdata():
    value = ((red >> 3) << 11) | ((green >> 2) << 5) | (blue >> 3)
    icon.extend(struct.pack("<H", value))
if len(icon) != 2056:
    raise SystemExit(f"Invalid OFF colour icon size: {len(icon)}")

header = struct.pack("<4sIIIIIIII", b"AURC", 36, len(data),
                     0x22000000, 0x22000000, 0, 0, 0, 0)
game = game_payload.read_bytes()
if game[:8] != b"OFFPKG01":
    raise SystemExit("Missing or invalid embedded OFF game-data package")
out.write_bytes(header + data + icon + game)
print(f"Built full-game AuroraOS app: {out} ({out.stat().st_size:,} bytes; lossless game data: {len(game):,} bytes)")
