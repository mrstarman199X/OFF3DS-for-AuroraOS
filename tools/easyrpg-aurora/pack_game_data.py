#!/usr/bin/env python3
"""Build a losslessly compressed, self-contained OFF game-data payload."""
from pathlib import Path
import argparse, struct, zlib
EXCLUDED_DIRS={".git",".github","src","tools","vendor","AuroraOS","package","build","build-off",".off-aurora-prefix","__pycache__"}
EXCLUDED_FILES={"RPG_RT.exe","OggDec.exe","OggDec.bat","uninstall.exe","README.md","README_FIRST.txt","BUILD_INFO.txt","LISEZ-MOI.txt",".gitignore",".gitattributes",".gitmodules"}
MAGIC=b"OFFPKG01"
def main():
 p=argparse.ArgumentParser(); p.add_argument("--source",type=Path,required=True); p.add_argument("--output",type=Path,required=True); a=p.parse_args()
 root=a.source.resolve()
 if not (root/"RPG_RT.ldb").is_file() or not (root/"RPG_RT.lmt").is_file(): raise SystemExit("Missing OFF database/map tree")
 files=[]
 for f in sorted(root.rglob("*")):
  if not f.is_file(): continue
  rel=f.relative_to(root)
  if any(part in EXCLUDED_DIRS for part in rel.parts) or f.name in EXCLUDED_FILES: continue
  name=rel.as_posix().encode("utf-8")
  if len(name)>65535: raise SystemExit(f"Path too long: {rel}")
  files.append((name,f))
 a.output.parent.mkdir(parents=True,exist_ok=True); total_in=total_out=0
 with a.output.open("wb") as out:
  out.write(MAGIC); out.write(struct.pack("<I",len(files)))
  for name,path in files:
   raw=path.read_bytes(); packed=zlib.compress(raw,9)
   out.write(struct.pack("<HHII",len(name),0,len(raw),len(packed))); out.write(name); out.write(packed)
   total_in+=len(raw); total_out+=len(packed)
 print(f"Packed {len(files)} files: {total_in:,} -> {total_out:,} bytes (lossless)")
if __name__=="__main__": main()
