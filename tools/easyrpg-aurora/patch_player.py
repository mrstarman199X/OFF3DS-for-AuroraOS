#!/usr/bin/env python3
"""Apply small, version-checked EasyRPG changes for the Old 3DS build."""
from pathlib import Path
import sys

root = Path(sys.argv[1] if len(sys.argv) > 1 else "vendor/easyrpg-player")
cache_cpp = root / "src" / "cache.cpp"
if not cache_cpp.is_file():
    raise SystemExit(f"EasyRPG source not found: {cache_cpp}")

text = cache_cpp.read_text(encoding="utf-8")
old = "\tconstexpr int cache_limit = 10 * 1024 * 1024;"
new = "\tconstexpr size_t cache_limit = 16 * 1024 * 1024;"
if text.count(new) == 1:
    print("Old-3DS bitmap cache patch already applied (16 MiB)")
elif text.count(old) == 1:
    cache_cpp.write_text(text.replace(old, new, 1), encoding="utf-8")
    print("Raised EasyRPG's retained bitmap cache from 10 MiB to 16 MiB")
else:
    raise SystemExit("Unexpected EasyRPG cache.cpp: refusing an unsafe patch")
