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
    "package", "game-data", "dedan-test", "build", "build-dedan",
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


def scan_projects(source: Path) -> list[Path]:
    found: list[Path] = []

    def walk(folder: Path, depth: int) -> None:
        if valid_project(folder):
            found.append(folder)
            # Keep scanning beneath a project root too: complete OFF
            # translations may be nested in folders with arbitrary names.
        if depth >= 5:
            return
        try:
            children = sorted(folder.iterdir(), key=lambda p: p.name.casefold())
        except OSError:
            return
        for child in children:
            if not child.is_dir() or child.is_symlink():
                continue
            if depth == 0 and child.name in ROOT_EXCLUDES:
                continue
            if child.name.startswith("."):
                continue
            walk(child, depth + 1)

    walk(source, 0)
    return found


def ignore_at_root(folder: str, names: list[str]) -> set[str]:
    # Exclude only repository/build scaffolding at the source root. Beneath
    # that level, retain arbitrary folder names so every language pack and
    # every EasyRPG Meta.ini override remains in its original place.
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

    projects = scan_projects(source)
    if not projects:
        raise SystemExit("No OFF translation with both RPG_RT.ldb and RPG_RT.lmt was found.")

    SOURCE_ROOT = source
    if destination.exists():
        shutil.rmtree(destination)
    destination.parent.mkdir(parents=True, exist_ok=True)
    shutil.copytree(source, destination, copy_function=shutil.copy2,
                    ignore=ignore_at_root, symlinks=False)

    # Confirm that all discovered project databases survived the copy.
    copied = []
    for project in projects:
        relative = project.relative_to(source)
        copied_root = destination / relative
        if not valid_project(copied_root):
            raise SystemExit(f"Conversion verification failed for translation folder: {relative or '.'}")
        copied.append(relative)

    if len(copied) > 32:
        raise SystemExit(f"OFF runner supports up to 32 translations; found {len(copied)}")
    index_path = destination / "OFF_TRANSLATIONS.idx"
    index_path.write_text(
        "".join((p.as_posix() if p.parts else ".") + "\\n" for p in copied),
        encoding="utf-8",
    )
    if len(index_path.read_text(encoding="utf-8").splitlines()) != len(copied):
        raise SystemExit("Translation index verification failed")

    return copied


def main() -> None:
    parser = argparse.ArgumentParser(description="Convert the complete OFF multi-translation project for AuroraOS.")
    parser.add_argument("--source", type=Path, required=True,
                        help="OFF project/repository folder containing the original game files")
    parser.add_argument("--destination", type=Path, required=True,
                        help="AuroraOS app data folder, normally .../Apps/C/OFF")
    args = parser.parse_args()

    projects = convert(args.source, args.destination)
    print(f"OFF AuroraOS conversion verified: {len(projects)} game database set(s)")
    for project in projects:
        label = project.as_posix() if str(project) != "." else "(default project at OFF root)"
        print(f"  preserved translation project: {label}")
    print("All other OFF files and language-specific folders were copied unchanged.")


if __name__ == "__main__":
    main()
