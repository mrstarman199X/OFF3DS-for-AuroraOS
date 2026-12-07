#!/usr/bin/env python3
"""Stage the original OFF game and requested banner audio for AuroraOS ROMFS."""
from pathlib import Path
import shutil
import sys

root = Path(__file__).resolve().parents[2]
out = Path(sys.argv[1]).resolve()
game = out / "OFF.fr"
game.mkdir(parents=True, exist_ok=True)

excluded_dirs = {
    ".git", ".github", "src", "tools", "vendor", "AuroraOS",
    "build", "build-off", "build-home-assets", "build-romfs", "package", "game-data",
    "__pycache__",
}
for item in root.iterdir():
    if item.is_dir():
        if item.name in excluded_dirs or item.name.startswith("."):
            continue
        shutil.copytree(item, game / item.name, dirs_exist_ok=True)
    elif item.is_file():
        name = item.name
        if (name.startswith("Map") and name.endswith(".lmu")) or name in {
            "RPG_RT.ini", "RPG_RT.ldb", "RPG_RT.lmt"
        }:
            shutil.copy2(item, game / name)

for name in ("OFF_battle_banner_400x240.gif", "peppersteak_banner_15s.wav"):
    source = root / name
    if not source.is_file():
        raise SystemExit(f"Missing required embedded asset: {name}")
    shutil.copy2(source, out / name)

for required in ("RPG_RT.ldb", "RPG_RT.lmt"):
    if not (game / required).is_file():
        raise SystemExit(f"ROMFS is missing OFF.fr/{required}")

files = [p for p in out.rglob("*") if p.is_file()]
print(f"Staged {len(files)} embedded files ({sum(p.stat().st_size for p in files):,} bytes)")
