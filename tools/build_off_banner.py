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


def fallback_icon(source: Path, output: Path) -> Path:
    """Render the repository's existing 32x32 OFF bitmap as a temporary icon."""
    rows = [line.rstrip("\r\n") for line in source.read_text(encoding="utf-8").splitlines()
            if not line.lstrip().startswith(";")]
    im = Image.new("RGBA", (32, 32), (0, 0, 0, 255))
    px = im.load()
    on = set("#*XO@8")
    for y in range(32):
        row = rows[y] if y < len(rows) else ""
        for x in range(min(32, len(row))):
            if row[x] in on:
                px[x, y] = (240, 240, 240, 255)
    im.resize((48, 48), Image.Resampling.NEAREST).save(output)
    return output


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--gif", required=True, type=Path)
    ap.add_argument("--jingle", required=True, type=Path)
    ap.add_argument("--icon", type=Path, help="the supplied 48x48 Zacharie mask PNG")
    ap.add_argument("--fallback-icon", required=True, type=Path)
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
                frame, (220, 128), method=Image.Resampling.LANCZOS,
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

        icon_path = a.icon
        if icon_path is None or not icon_path.is_file():
            icon_path = fallback_icon(a.fallback_icon, work / "OFF-fallback-icon.png")
            print("WARNING: Zacharie's mask image was not supplied; using the repository's existing OFF icon temporarily.")
        else:
            print(f"Using supplied Home Menu icon: {icon_path}")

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
