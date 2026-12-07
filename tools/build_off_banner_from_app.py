#!/usr/bin/env python3
"""Create an animated OFF Home Menu banner from the exact game's own title art.

The input is the already-built self-contained OFF.bin. Its embedded OFFPK archive
is read without extracting or changing the game data. The banner uses the
original Title/off.png and game.ico; no replacement or generated artwork is used.
"""
from __future__ import annotations

import argparse
import io
import math
import struct
import tempfile
import zipfile
from pathlib import Path
import sys

from PIL import Image, ImageOps


def embedded_game_files(app: Path) -> bytes:
    data = app.read_bytes()
    if data[:4] != b"AURC" or len(data) < 52:
        raise SystemExit("Input is not a complete AuroraOS application")
    footer = data[-16:]
    if footer[:8] != b"OFFPK01\0":
        raise SystemExit("Input does not contain the embedded OFF game archive")
    offset, size = struct.unpack("<II", footer[8:])
    if offset < 36 or size <= 0 or offset + size != len(data) - 16:
        raise SystemExit("Embedded OFF archive bounds are invalid")
    with zipfile.ZipFile(io.BytesIO(data[offset:offset + size])) as archive:
        bad = archive.testzip()
        if bad:
            raise SystemExit(f"Embedded OFF archive CRC failure: {bad}")
        title = archive.read("OFF.fr/Title/off.png")
    return title


def make_animated_gif(title_bytes: bytes, path: Path) -> None:
    source = Image.open(io.BytesIO(title_bytes)).convert("RGBA")
    source.thumbnail((400, 240), Image.Resampling.LANCZOS)
    base = Image.new("RGBA", (400, 240), (0, 0, 0, 255))
    base.alpha_composite(source, ((400 - source.width) // 2, (240 - source.height) // 2))
    frames = []
    # A restrained rocking motion animates the original OFF title mark without
    # redrawing, replacing, or cropping its artwork.
    for i in range(24):
        angle = 2.5 * math.sin(2.0 * math.pi * i / 24.0)
        frame = base.rotate(angle, resample=Image.Resampling.BICUBIC,
                            center=(200, 120), fillcolor=(0, 0, 0, 255))
        frames.append(frame.convert("RGB"))
    path.parent.mkdir(parents=True, exist_ok=True)
    frames[0].save(path, format="GIF", save_all=True, append_images=frames[1:],
                   duration=140, loop=0, disposal=2, optimize=True)


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--app", required=True, type=Path, help="known-good self-contained OFF.bin")
    ap.add_argument("--banner-studio", required=True, type=Path)
    ap.add_argument("--icon", required=True, type=Path, help="original OFF game.ico from the source tree")
    ap.add_argument("--output", required=True, type=Path)
    args = ap.parse_args()

    title_bytes = embedded_game_files(args.app)
    sys.path.insert(0, str(args.banner_studio.resolve()))
    from bnrkit import project, container

    with tempfile.TemporaryDirectory(prefix="off-native-banner-") as td:
        work = Path(td)
        gif_path = work / "OFF-title-animation.gif"
        icon_path = work / "OFF-mask.ico"
        export_icon = work / "OFF-aShop-icon.png"
        make_animated_gif(title_bytes, gif_path)
        icon_path.write_bytes(args.icon.read_bytes())

        icon = Image.open(icon_path).convert("RGBA")
        if icon.size != (48, 48):
            raise SystemExit(
                f"Home Menu icon must be the supplied pre-cropped 48x48 image; got {icon.size}"
            )
        icon.save(export_icon, format="PNG", optimize=True)
        if export_icon.stat().st_size > 16 * 1024:
            raise SystemExit("The 48x48 aShop icon exceeds 16 KiB")

        gif = Image.open(gif_path)
        frame_paths = []
        durations = []
        for i in range(gif.n_frames):
            gif.seek(i)
            frame = ImageOps.pad(gif.convert("RGBA"), (220, 132),
                                 method=Image.Resampling.LANCZOS,
                                 color=(0, 0, 0, 0), centering=(0.5, 0.5))
            frame_path = work / f"frame_{i:02d}.png"
            frame.save(frame_path, optimize=True)
            frame_paths.append(frame_path)
            durations.append(max(1, int(gif.info.get("duration", 140))))
        gif.close()

        base_ms = min(durations)
        sequence = []
        for frame_path, duration in zip(frame_paths, durations):
            sequence.extend([frame_path] * max(1, int(round(duration / base_ms))))
        steps = len(sequence)
        if steps < 2 or steps > 48:
            raise SystemExit(f"Invalid animated banner frame count: {steps}")

        total_seconds = sum(durations) / 1000.0
        speed = 360.0 / total_seconds
        radius = 1.0 / (2.0 * math.sin(math.pi / steps))

        p = project.default_project()
        p["title"] = "OFF"
        p["author"] = "OFF"
        p["texture"] = {"max_size": 256, "format": "i8", "dither": True}
        p["mesh"] = {"position_bits": 12}
        p["view"] = {
            "auto": False, "pitch": 0.0, "yaw": 0.0, "fov": 17.0,
            "background_top": [0, 0, 0], "background": [0, 0, 0],
            "opaque": True, "eye": [0.0, 0.0, radius + 2.0],
            "target": [0.0, 0.0, 0.0],
        }
        p["sky"] = {"path": "", "scroll_u": 0.0, "scroll_v": 0.0,
                    "strength": 255, "size": 64, "format": "i8"}
        p["bloom"] = {"enabled": False, "intensity": 1.0, "radius": 6.0}
        p["image"] = {"path": "", "screen": "top", "x": 0, "y": 0,
                      "scale": 1.0, "format": "auto"}
        p["icon"] = {"path": str(export_icon.resolve()), "format": "auto",
                     "animation": True}
        # BannerStudio's built-in short jingle is used; no unrelated game SFX
        # are substituted for a Home Menu jingle.
        anchor = project.default_node("OFF carousel", project.ANCHOR)
        anchor["spin"] = [0.0, speed, 0.0]
        nodes = [anchor]
        for i, frame_path in enumerate(sequence):
            angle = -2.0 * math.pi * i / steps
            node = project.default_node(f"frame{i:02d}", project.IMAGE + str(frame_path))
            node["size"] = 1.0
            node["parent"] = "OFF carousel"
            node["offset"] = [radius * math.sin(angle), 0.0, radius * math.cos(angle)]
            node["rotation"] = [0.0, math.degrees(angle), 0.0]
            node["scale"] = [1.0, 1.03, 1.0]
            node["follow_rotation"] = True
            node["unlit"] = True
            nodes.append(node)
        p["nodes"] = nodes

        args.output.parent.mkdir(parents=True, exist_ok=True)
        blob = None
        for fmt, cap in (("i8", 256), ("i4", 256), ("i8", 128)):
            p["texture"]["format"] = fmt
            p["texture"]["max_size"] = cap
            blob, _ = project.build_file(p, str(args.output), cache=project.Cache())
            if len(blob) <= 1024 * 1024:
                break
        if blob is None or len(blob) > 1024 * 1024:
            raise SystemExit(f"BNR exceeds the 1 MiB banner limit: {len(blob):,} bytes")
        parsed = container.read(blob)
        if not parsed.icon or len(parsed.nodes) != steps + 1:
            raise SystemExit("Generated OFF BNR failed icon or animated-scene validation")
        print(f"Built OFF BNR v3: {len(blob):,} bytes; {len(frame_paths)} animated frames; "
              f"{total_seconds:.2f}s loop; original Title/off.png and game.ico")
        print(f"Exported 48x48 aShop icon: {export_icon.stat().st_size:,} bytes")
        # Keep the icon beside the output for the workflow's aShop artifact.
        args.output.with_name("OFF-aShop-icon.png").write_bytes(export_icon.read_bytes())
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
