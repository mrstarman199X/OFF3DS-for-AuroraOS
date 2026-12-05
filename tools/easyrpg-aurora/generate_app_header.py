#!/usr/bin/env python3
from pathlib import Path
import importlib.util
import sys

sdk = Path(sys.argv[1]).resolve()
output = Path(sys.argv[2]).resolve()
icon_path = Path(sys.argv[3]).resolve() if len(sys.argv) > 3 else None
spec = importlib.util.spec_from_file_location("aurcc", sdk / "aurcc.py")
if spec is None or spec.loader is None:
    raise SystemExit("Could not load AuroraOS SDK build helper")
aurcc = importlib.util.module_from_spec(spec)
spec.loader.exec_module(aurcc)
output.parent.mkdir(parents=True, exist_ok=True)
title = sys.argv[4] if len(sys.argv) > 4 else "OFF"\noutput.write_text(aurcc.header_asm(aurcc.load_icon(icon_path), title), encoding="ascii")
