#!/usr/bin/env python3
"""Append the French OFF game-data ZIP to an AuroraOS AURC app.

The OS loader reads only the AURC payload. The native OFF runtime locates the
OFFPK01 footer and streams this archive directly from the same .bin.
"""
from __future__ import annotations

import argparse
import os
from pathlib import Path
import shutil
import struct
import subprocess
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


def is_audio_wav(name: str) -> bool:
    return (name.startswith(("OFF.fr/Music/", "OFF.fr/Sound/"))
            and name.lower().endswith(".wav"))


def transcode_wav_to_adpcm(source, destination) -> bool:
    """Preconvert OFF audio to the engine's native mono 22.05 kHz IMA-ADPCM path."""
    with tempfile.NamedTemporaryFile(prefix="off-adpcm-", suffix=".wav") as tmp:
        result = subprocess.run(
            ["ffmpeg", "-nostdin", "-y", "-v", "error", "-i", "pipe:0",
             "-vn", "-ac", "1", "-ar", "22050", "-c:a", "adpcm_ima_wav",
             tmp.name],
            input=source.read(), stdout=subprocess.DEVNULL, stderr=subprocess.PIPE
        )
        if result.returncode != 0 or os.path.getsize(tmp.name) <= 44:
            raise SystemExit("Could not convert OFF WAV audio to IMA-ADPCM: " +
                             result.stderr.decode("utf-8", "replace"))
        with open(tmp.name, "rb") as encoded:
            shutil.copyfileobj(encoded, destination, length=1024 * 1024)
    return True

def is_audio_mp3(name: str) -> bool:
    return name.startswith("OFF.fr/Music/") and name.lower().endswith(".mp3")

def is_precompressed_image(name: str) -> bool:
    # PNG assets are already compressed. Avoid an unnecessary second DEFLATE
    # pass when the Old 3DS loads maps, faces, characters and menu graphics.
    return Path(name).suffix.lower() in {".png", ".jpg", ".jpeg", ".gif", ".webp"}

MAX_AUDIO_PCM_BYTES = 8 * 1024 * 1024

def validate_ima_adpcm_wav(stream, name: str, file_size: int) -> None:
    header = stream.read(256)
    if len(header) < 44 or header[:4] != b"RIFF" or header[8:12] != b"WAVE":
        raise SystemExit(f"OFF audio entry is not a RIFF/WAVE file: {name}")
    riff_size = struct.unpack_from("<I", header, 4)[0]
    if riff_size != file_size - 8:
        raise SystemExit(f"OFF audio has an invalid RIFF length: {name}")
    offset = 12
    fmt = None
    fact_samples = None
    data_size = None
    data_offset = None
    while offset + 8 <= len(header):
        chunk = header[offset:offset + 4]
        chunk_size = struct.unpack_from("<I", header, offset + 4)[0]
        if chunk == b"fmt ":
            if chunk_size < 20 or offset + 30 > len(header):
                break
            codec, channels, sample_rate = struct.unpack_from("<HHI", header, offset + 8)
            block_align = struct.unpack_from("<H", header, offset + 20)[0]
            samples_per_block = struct.unpack_from("<H", header, offset + 26)[0]
            fmt = (codec, channels, sample_rate, block_align, samples_per_block)
        elif chunk == b"fact":
            if chunk_size < 4 or offset + 12 > len(header):
                break
            fact_samples = struct.unpack_from("<I", header, offset + 8)[0]
        elif chunk == b"data":
            data_size = chunk_size
            data_offset = offset + 8
            break
        offset += 8 + chunk_size + (chunk_size & 1)
    if not fmt or fact_samples is None or data_size is None or data_offset is None:
        raise SystemExit(f"OFF audio is missing a valid fmt/fact/data chunk: {name}")
    codec, channels, sample_rate, block_align, samples_per_block = fmt
    if codec != 0x0011 or channels != 1 or sample_rate != 22050 or not block_align or not samples_per_block:
        raise SystemExit(
            f"OFF audio has wrong runtime format in {name}: "
            f"codec=0x{codec:04x}, channels={channels}, rate={sample_rate}"
        )
    if data_size != file_size - data_offset:
        raise SystemExit(f"OFF audio has an invalid data length: {name}")
    decoded_bytes = fact_samples * channels * 2
    if fact_samples <= 0 or decoded_bytes > MAX_AUDIO_PCM_BYTES:
        raise SystemExit(
            f"OFF audio exceeds the 8 MiB Old 3DS playback pool in {name}: "
            f"{decoded_bytes} decoded bytes"
        )


def write_mp3_entry(dst: zipfile.ZipFile, name: str, opener, info=None) -> bool:
    copied = zipfile.ZipInfo(name, info.date_time if info else (1980, 1, 1, 0, 0, 0))
    copied.compress_type = zipfile.ZIP_STORED
    if info:
        copied.external_attr = info.external_attr
        copied.create_system = info.create_system
    with tempfile.TemporaryDirectory(prefix="off-audio-") as td:
        wav_path = Path(td) / "converted.wav"
        with opener() as source:
            audio = source.read()
        result = subprocess.run(
            ["ffmpeg", "-nostdin", "-y", "-v", "error", "-i", "pipe:0",
             "-vn", "-ac", "1", "-ar", "22050", "-c:a", "adpcm_ima_wav", str(wav_path)],
            input=audio, stdout=subprocess.DEVNULL, stderr=subprocess.PIPE
        )
        if result.returncode != 0 or not wav_path.is_file():
            raise SystemExit("Could not convert OFF MP3 music to mono IMA-ADPCM WAV: " +
                             result.stderr.decode("utf-8", "replace"))
        with wav_path.open("rb") as source, dst.open(copied, "w") as target:
            shutil.copyfileobj(source, target, length=1024 * 1024)
    return True


def write_entry(dst: zipfile.ZipFile, name: str, opener, info=None) -> bool:
    copied = zipfile.ZipInfo(name, info.date_time if info else (1980, 1, 1, 0, 0, 0))
    copied.compress_type = (zipfile.ZIP_STORED if is_precompressed_image(name) else zipfile.ZIP_DEFLATED)
    if info:
        copied.external_attr = info.external_attr
        copied.create_system = info.create_system
        copied.flag_bits = info.flag_bits

    if is_audio_wav(name):
        # IMA-ADPCM is already compressed; STORE avoids a second zlib pass at runtime.
        copied.compress_type = zipfile.ZIP_STORED
        with tempfile.SpooledTemporaryFile(max_size=8 * 1024 * 1024) as tmp:
            with opener() as source:
                converted = transcode_wav_to_adpcm(source, tmp)
            tmp.seek(0)
            with dst.open(copied, "w") as target:
                shutil.copyfileobj(tmp, target, length=1024 * 1024)
            return converted

    with opener() as source, dst.open(copied, "w") as target:
        shutil.copyfileobj(source, target, length=1024 * 1024)
    return False


def build_from_root(root: Path, output: Path) -> tuple[int, int]:
    added = converted = 0
    if not (root / "Music").is_dir():
        raise SystemExit("the source checkout has no Music directory; use --source-zip OFF.zip")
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
                        if is_audio_mp3(arc):
                            # Keep the exact .mp3 filename referenced by OFF events.
                            # The RIFF signature selects dr_wav at runtime.
                            converted += write_mp3_entry(z, arc, lambda p=path: p.open("rb"))
                        else:
                            converted += write_entry(z, arc, lambda p=path: p.open("rb"))
                        added += 1
        for path in sorted(root.glob("Map*.lmu")):
            arc = "OFF.fr/" + path.name
            converted += write_entry(z, arc, lambda p=path: p.open("rb"))
            added += 1
        for name in GAME_FILES:
            path = root / name
            if path.is_file():
                arc = "OFF.fr/" + name
                converted += write_entry(z, arc, lambda p=path: p.open("rb"))
                added += 1
    return added, converted


def build_from_zip(source: Path, output: Path) -> tuple[int, int]:
    added = converted = 0
    with zipfile.ZipFile(source, "r") as src, zipfile.ZipFile(
        output, "w", compression=zipfile.ZIP_DEFLATED, compresslevel=9,
        allowZip64=True
    ) as dst:
        for info in src.infolist():
            if info.is_dir() or not is_game_file(info.filename):
                continue
            if is_audio_mp3(info.filename):
                # Preserve the game event's original path; AudioDecoder sniffs RIFF.
                converted += write_mp3_entry(
                    dst, info.filename, lambda i=info: src.open(i, "r"), info
                )
            else:
                converted += write_entry(
                    dst, info.filename, lambda i=info: src.open(i, "r"), info
                )
            added += 1
    return added, converted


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
        count, converted = (build_from_zip(args.source_zip, archive) if args.source_zip
                            else build_from_root(args.root, archive))
        if not count:
            raise SystemExit("no OFF game files were found to package")
        with zipfile.ZipFile(archive, "r") as z:
            bad = z.testzip()
            if bad:
                raise SystemExit(f"generated archive failed CRC validation: {bad}")
            audio_count = 0
            for info in z.infolist():
                if info.is_dir():
                    continue
                name = info.filename.lower()
                if name.endswith(".png") and info.compress_type != zipfile.ZIP_STORED:
                    raise SystemExit(f"PNG should be stored without a second DEFLATE pass: {info.filename}")
                if "/music/" in name or "/sound/" in name:
                    if info.compress_type != zipfile.ZIP_STORED:
                        raise SystemExit(f"audio should be stored in the embedded archive: {info.filename}")
                    with z.open(info, "r") as stream:
                        validate_ima_adpcm_wav(stream, info.filename, info.file_size)
                    audio_count += 1
            if audio_count == 0:
                raise SystemExit("embedded OFF archive contains no playable Music/Sound files")
            print(f"Validated {audio_count} mono 22.05 kHz IMA-ADPCM music/sound files")
        offset, size = append_archive(args.app, archive)
    with args.app.open("rb") as f:
        f.seek(-FOOTER_SIZE, os.SEEK_END)
        footer = f.read(FOOTER_SIZE)
    if footer[:8] != FOOTER_MAGIC or struct.unpack("<II", footer[8:]) != (offset, size):
        raise SystemExit("embedded OFF pack footer failed verification")
    print(f"Embedded {count} French game files: {size:,} bytes at {offset:,}")
    print(f"Encoded {converted} audio files as mono IMA-ADPCM WAV for the 3DS mixer")
    print(f"Self-contained app: {args.app.stat().st_size:,} bytes")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
