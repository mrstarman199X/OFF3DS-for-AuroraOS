#!/usr/bin/env python3
"""Build the OFF Home Menu banner from the supplied animated GIF and jingle.

The GIF is not flattened: its frames become a rotating, texture-mapped strip
inside AuroraOS's animated BNR v3 scene. Repeated nodes preserve longer GIF
frame holds without duplicating their texture data.
"""
from __future__ import annotations

import argparse
import math
from pathlib import Path
import sys
import tempfile

from PIL import Image, ImageOps


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--gif", required=True, type=Path)
    ap.add_argument("--jingle", required=True, type=Path)
    ap.add_argument("--icon", required=True, type=Path, help="the supplied Zacharie mask PNG")
    ap.add_argument("--export-icon", required=True, type=Path, help="48x48 PNG for aShop publishing")
    ap.add_argument("--banner-studio", required=True, type=Path)
    ap.add_argument("--output", required=True, type=Path)
    a = ap.parse_args()

    if not a.gif.is_file() or not a.jingle.is_file():
        raise SystemExit("The OFF animated GIF and Home Menu jingle are required")
    sys.path.insert(0, str(a.banner_studio.resolve()))
    from bnrkit import project, container  # noqa: E402

    with tempfile.TemporaryDirectory(prefix="off-home-banner-") as td:
        work = Path(td)
        gif = Image.open(a.gif)
        frames = []
        durations = []
        for i in range(getattr(gif, "n_frames", 1)):
            gif.seek(i)
            frame = gif.convert("RGBA")
            frame = ImageOps.pad(
                frame, (240, 144), method=Image.Resampling.LANCZOS,
                color=(0, 0, 0, 0), centering=(0.5, 0.5)
            )
            path = work / f"frame_{i:02d}.png"
            frame.save(path, optimize=True)
            frames.append(path)
            durations.append(max(1, int(gif.info.get("duration", 140))))
        gif.close()

        base_ms = min(durations)
        sequence = []
        for path, duration in zip(frames, durations):
            repeats = max(1, int(round(duration / base_ms)))
            sequence.extend([path] * repeats)
        if not sequence or len(sequence) > 48:
            raise SystemExit(f"GIF produces {len(sequence)} banner steps; BNR supports at most 48 textures")

        total_seconds = sum(durations) / 1000.0
        steps = len(sequence)
        speed = 360.0 / total_seconds
        radius = 1.0 / (2.0 * math.sin(math.pi / steps))
        camera_distance = 2.0

        if not a.icon.is_file():
            raise SystemExit("Zacharie's mask PNG is required; refusing to substitute unrelated artwork.")
        icon_image = Image.open(a.icon).convert("RGBA")
        icon_image = ImageOps.fit(icon_image, (48, 48), method=Image.Resampling.NEAREST)
        a.export_icon.parent.mkdir(parents=True, exist_ok=True)
        icon_image.save(a.export_icon, format="PNG", optimize=True)
        if a.export_icon.stat().st_size > 16 * 1024:
            raise SystemExit("The 48x48 aShop icon exceeds 16 KiB after PNG optimization.")
        icon_path = a.export_icon.resolve()
        print(f"Using Zacharie's supplied mask for Home Menu and aShop: 48x48, {a.export_icon.stat().st_size:,} bytes")

        p = project.default_project()
        p["title"] = "OFF"
        p["author"] = "OFF"
        p["texture"] = {"max_size": 256, "format": "i8", "dither": True}
        p["mesh"] = {"position_bits": 12}
        p["view"] = {
            "auto": False, "pitch": 0.0, "yaw": 0.0, "fov": 17.0,
            "background_top": [0, 0, 0], "background": [0, 0, 0],
            "opaque": True, "eye": [0.0, 0.0, radius + camera_distance],
            "target": [0.0, 0.0, 0.0],
        }
        p["sky"] = {"path": "", "scroll_u": 0.0, "scroll_v": 0.0,
                    "strength": 255, "size": 64, "format": "i8"}
        p["bloom"] = {"enabled": False, "intensity": 1.0, "radius": 6.0}
        p["image"] = {"path": "", "screen": "top", "x": 0, "y": 0,
                      "scale": 1.0, "format": "auto"}
        p["icon"] = {"path": str(icon_path.resolve()), "format": "auto",
                     "animation": True}
        p["jingle"] = {
            "source": str(a.jingle.resolve()), "codec": "dsp", "rate": 16000,
            "channels": 2, "max_seconds": 3.0, "normalise": True,
            "trim": True, "loop": False,
        }

        anchor = project.default_node("OFF carousel", project.ANCHOR)
        anchor["spin"] = [0.0, speed, 0.0]
        nodes = [anchor]
        for i, frame_path in enumerate(sequence):
            angle = -2.0 * math.pi * i / steps
            node = project.default_node(f"frame{i:02d}", project.IMAGE + str(frame_path))
            node["size"] = 1.0
            node["parent"] = "OFF carousel"
            node["offset"] = [radius * math.sin(angle), 0.0,
                              radius * math.cos(angle)]
            node["rotation"] = [0.0, math.degrees(angle), 0.0]
            node["scale"] = [1.0, 1.03, 1.0]
            node["follow_rotation"] = True
            node["unlit"] = True
            nodes.append(node)
        p["nodes"] = nodes

        a.output.parent.mkdir(parents=True, exist_ok=True)
        blob = None
        for fmt, cap in (("i8", 256), ("i4", 256), ("i8", 128)):
            p["texture"]["format"] = fmt
            p["texture"]["max_size"] = cap
            blob, _ = project.build_file(p, str(a.output), cache=project.Cache())
            if len(blob) <= 1024 * 1024:
                break
        if blob is None or len(blob) > 1024 * 1024:
            raise SystemExit(f"Generated BNR is larger than AuroraOS's 1 MiB banner limit: {len(blob):,} bytes")

        parsed = container.read(blob)
        if not parsed.icon or not parsed.jingle or len(parsed.nodes) != steps + 1:
            raise SystemExit("Generated BNR failed icon, jingle or animated-scene validation")
        print(f"Built animated OFF Home Menu banner: {len(blob):,} bytes, "
              f"{len(frames)} source frames / {steps} timed steps, "
              f"{total_seconds:.2f}s loop, 3s jingle")
        print(f"BNR textures: {len(parsed.textures)}; scene nodes: {len(parsed.nodes)}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
