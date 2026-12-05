#!/usr/bin/env python3
"""OFF-specific AuroraOS data converter.

The game database, maps, event commands, scripts, graphics and sound remain in
their original RPG Maker 2003 formats. EasyRPG Player interprets them at run
time. This tool only assembles the OFF project tree for the AuroraOS runner;
it does not flatten, rename, recompress or discard language-specific data.
"""
from __future__ import annotations

import argparse
import shutil
from pathlib import Path

ROOT_EXCLUDES = {
    ".git", ".github", ".vscode", "src", "tools", "vendor", "AuroraOS",
    "package", "game-data", "build", "build-off",
    ".off-aurora-prefix", "__pycache__",
}
ROOT_FILE_EXCLUDES = {
    ".gitignore", ".gitattributes", ".gitmodules",
    "README.md", "README_FIRST.txt",
    "RPG_RT.exe", "OggDec.exe", "OggDec.bat", "uninstall.exe",
}
OFF_SIGNATURES = (
    Path("Monster") / "dedan.png",
    Path("Title") / "off.png",
)


def valid_project(folder: Path) -> bool:
    return (folder / "RPG_RT.ldb").is_file() and (folder / "RPG_RT.lmt").is_file()


def ignore_at_root(folder: str, names: list[str]) -> set[str]:
    if Path(folder).resolve() != SOURCE_ROOT:
        return set()
    return {name for name in names if name in ROOT_EXCLUDES or name in ROOT_FILE_EXCLUDES}

SOURCE_ROOT = Path(".")


def convert(source: Path, destination: Path) -> list[Path]:
    global SOURCE_ROOT
    source = source.resolve()
    destination = destination.resolve()
    if not source.is_dir():
        raise SystemExit(f"OFF source folder does not exist: {source}")

    # This is deliberately not a generic RPG Maker converter. Require OFF's
    # own battle and title assets in addition to its RPG_RT database files.
    for signature in OFF_SIGNATURES:
        if not (source / signature).is_file():
            raise SystemExit(f"Not an OFF data set: required file is missing: {signature}")

    # This full-game build has one OFF project at the app-data root.
    # The full-game build uses the single OFF project at the app-data root.
    if not valid_project(source):
        raise SystemExit("OFF root must contain RPG_RT.ldb and RPG_RT.lmt.")
    SOURCE_ROOT = source
    if destination.exists():
        shutil.rmtree(destination)
    destination.parent.mkdir(parents=True, exist_ok=True)
    shutil.copytree(source, destination, copy_function=shutil.copy2,
                    ignore=ignore_at_root, symlinks=False)
    if not valid_project(destination):
        raise SystemExit("OFF database copy verification failed")
    return [Path(".")]


def main() -> None:
    parser = argparse.ArgumentParser(description="Package the full OFF game project for AuroraOS.")
    parser.add_argument("--source", type=Path, required=True,
                        help="OFF project/repository folder containing the original game files")
    parser.add_argument("--destination", type=Path, required=True,
                        help="AuroraOS app data folder, normally .../Apps/C/OFF")
    args = parser.parse_args()

    projects = convert(args.source, args.destination)
    print("OFF AuroraOS full-game data copy verified at the app folder root.")
    print("Original maps, graphics, event data, and audio files were copied unchanged.")


if __name__ == "__main__":
    main()
