#!/usr/bin/env python3
"""Apply version-checked EasyRPG changes for the Old 3DS build."""
from pathlib import Path
import sys

root = Path(sys.argv[1] if len(sys.argv) > 1 else "vendor/easyrpg-player")
cache_cpp = root / "src" / "cache.cpp"
filefinder_h = root / "src" / "filefinder.h"

if not cache_cpp.is_file() or not filefinder_h.is_file():
    raise SystemExit("EasyRPG cache.cpp/filefinder.h not found")

text = cache_cpp.read_text(encoding="utf-8")
old = "\tconstexpr int cache_limit = 10 * 1024 * 1024;"
new = "\tconstexpr size_t cache_limit = 24 * 1024 * 1024;"
if text.count(new) == 1:
    print("Old-3DS bitmap cache already set to 24 MiB")
elif text.count(old) == 1:
    cache_cpp.write_text(text.replace(old, new, 1), encoding="utf-8")
    print("Raised retained bitmap cache from 10 MiB to 24 MiB")
else:
    raise SystemExit("Unexpected EasyRPG cache.cpp: refusing an unsafe patch")

header = filefinder_h.read_text(encoding="utf-8")
old_types = 'constexpr const auto IMG_TYPES = Utils::MakeSvArray(".bmp", ".png", ".xyz");'
new_types = 'constexpr const auto IMG_TYPES = Utils::MakeSvArray(".bmp", ".xyz", ".png");'
if header.count(new_types) == 1:
    print("XYZ image cache sidecars already prioritized")
elif header.count(old_types) == 1:
    filefinder_h.write_text(header.replace(old_types, new_types, 1), encoding="utf-8")
    print("Prioritized preconverted XYZ image cache sidecars")
else:
    raise SystemExit("Unexpected EasyRPG filefinder.h: refusing an unsafe patch")
