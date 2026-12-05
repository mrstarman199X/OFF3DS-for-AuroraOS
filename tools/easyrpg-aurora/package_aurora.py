#!/usr/bin/env python3
from pathlib import Path
import struct
import subprocess
import sys

elf = Path(sys.argv[1])
out = Path(sys.argv[2])
objcopy = sys.argv[3]
payload = out.with_suffix(".payload")
subprocess.run([objcopy, "-O", "binary", str(elf), str(payload)], check=True)
data = payload.read_bytes()
header = struct.pack("<4sIIIIIIII", b"AURC", 36, len(data),
                     0x22000000, 0x22000000, 0, 0, 0, 0)
out.write_bytes(header + data)
print(f"Built AuroraOS app: {out} ({out.stat().st_size:,} bytes)")
