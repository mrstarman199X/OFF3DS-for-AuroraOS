#!/usr/bin/env python3
"""Append a ZIP game-data pack to an AuroraOS AURC app.

The app loader ignores bytes after its declared payload and icon/banner. The
native OFF runtime reads the final OFFPK01 footer and streams this ZIP from the
same .bin on first launch. No separate SD-card game folder is required.
"""
from __future__ import annotations

import argparse
import os
from pathlib import Path
import shutil
import struct
import tempfile
import zipfile

FOOTER_MAGIC = b"OFFPK01\0"
FOOTER_SIZE = 16
GAME_DIRS = (
    "Backdrop", "Battle", "Battle2", "BattleCharSet", "BattleWeapon",
    "CharSet", "ChipSet", "FaceSet", "Frame", "GameOver", "Monster",
    "Movie", "Music", "Panorama", "Picture", "Sound", "System", "System2",
    "Title",
)
GAME_FILES = ("RPG_RT.ldb", "RPG_RT.lmt", "RPG_RT.ini", "Profont.fon")
EXCLUDED = {
    "RPG_RT.exe", "OggDec.exe", "uninstall.exe", "uninst.ico",
    "game.ico", "web.ico", "Ogg2Wav.bat", "OFF_Soluce.txt",
    "README_FIRST.txt", "LISEZ-MOI.txt",
}


def is_game_file(name: str) -> bool:
    if not name.startswith("OFF.fr/"):
        return False
    rel = name[7:].replace("\\", "/")
    base = rel.rsplit("/", 1)[-1]
    if base in EXCLUDED or not rel:
        return False
    if rel.lower().endswith((".exe", ".dll", ".bat", ".com", ".ico")):
        return False
    return True


def build_from_root(root: Path, output: Path) -> int:
    added = 0
    with zipfile.ZipFile(output, "w", compression=zipfile.ZIP_DEFLATED,
                         compresslevel=9, allowZip64=True) as z:
        for folder in GAME_DIRS:
            base = root / folder
            if not base.is_dir():
                continue
            for path in sorted(base.rglob("*")):
                if path.is_file():
                    arc = "OFF.fr/" + path.relative_to(root).as_posix()
                    if is_game_file(arc):
                        z.write(path, arc)
                        added += 1
        for pattern in ("Map*.lmu",):
            for path in sorted(root.glob(pattern)):
                z.write(path, "OFF.fr/" + path.name)
                added += 1
        for name in GAME_FILES:
            path = root / name
            if path.is_file():
                z.write(path, "OFF.fr/" + name)
                added += 1
    return added


def build_from_zip(source: Path, output: Path) -> int:
    added = 0
    with zipfile.ZipFile(source, "r") as src, zipfile.ZipFile(
        output, "w", compression=zipfile.ZIP_DEFLATED, compresslevel=9,
        allowZip64=True
    ) as dst:
        for info in src.infolist():
            if info.is_dir():
                continue
            if not is_game_file(info.filename):
                continue
            copied = zipfile.ZipInfo(info.filename, info.date_time)
            copied.compress_type = zipfile.ZIP_DEFLATED
            copied.external_attr = info.external_attr
            copied.create_system = info.create_system
            with src.open(info, "r") as source, dst.open(copied, "w") as target:
                shutil.copyfileobj(source, target, length=1024 * 1024)
            added += 1
    return added


def strip_previous_pack(app: Path) -> None:
    size = app.stat().st_size
    if size < FOOTER_SIZE:
        return
    with app.open("rb") as f:
        f.seek(-FOOTER_SIZE, os.SEEK_END)
        footer = f.read(FOOTER_SIZE)
    if footer[:8] != FOOTER_MAGIC:
        return
    offset, archive_size = struct.unpack("<II", footer[8:])
    if offset + archive_size != size - FOOTER_SIZE:
        raise SystemExit("OFFPK01 footer is inconsistent; refusing to alter the app")
    with app.open("r+b") as f:
        f.truncate(offset)


def append_archive(app: Path, archive: Path) -> tuple[int, int]:
    strip_previous_pack(app)
    offset = app.stat().st_size
    size = archive.stat().st_size
    if offset > 0xFFFFFFFF or size > 0xFFFFFFFF:
        raise SystemExit("OFF archive exceeds the 32-bit pack index limit")
    with app.open("ab") as dst, archive.open("rb") as src:
        shutil.copyfileobj(src, dst, length=1024 * 1024)
        dst.write(FOOTER_MAGIC + struct.pack("<II", offset, size))
    return offset, size


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--app", required=True, type=Path)
    ap.add_argument("--root", type=Path, help="game-data root in the source checkout")
    ap.add_argument("--source-zip", type=Path, help="full OFF.zip from the Library")
    args = ap.parse_args()
    if bool(args.root) == bool(args.source_zip):
        ap.error("provide exactly one of --root or --source-zip")
    if not args.app.is_file():
        raise SystemExit(f"app not found: {args.app}")
    with tempfile.TemporaryDirectory(prefix="offpack-") as td:
        archive = Path(td) / "OFF.fr.zip"
        count = (build_from_zip(args.source_zip, archive) if args.source_zip
                 else build_from_root(args.root, archive))
        if not count:
            raise SystemExit("no OFF game files were found to package")
        with zipfile.ZipFile(archive, "r") as z:
            bad = z.testzip()
            if bad:
                raise SystemExit(f"generated archive failed CRC validation: {bad}")
        offset, size = append_archive(args.app, archive)
    with args.app.open("rb") as f:
        f.seek(-FOOTER_SIZE, os.SEEK_END)
        footer = f.read(FOOTER_SIZE)
    if footer[:8] != FOOTER_MAGIC or struct.unpack("<II", footer[8:]) != (offset, size):
        raise SystemExit("embedded OFF pack footer failed verification")
    print(f"Embedded {count} French game files: {size:,} bytes at {offset:,}")
    print(f"Self-contained app: {args.app.stat().st_size:,} bytes")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
