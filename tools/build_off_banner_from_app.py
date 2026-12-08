#!/usr/bin/env python3
"""Build an AuroraOS BNR v3 banner from the exact supplied OFF GIF/WAV and OFF.zip icon."""
from __future__ import annotations
import argparse, io, math, struct, tempfile, zipfile, sys
from pathlib import Path
from PIL import Image, ImageOps

def face_set(app: Path) -> bytes:
    data=app.read_bytes()
    if data[:4] != b"AURC" or len(data)<52: raise SystemExit("Input is not a complete AuroraOS application")
    footer=data[-16:]
    if footer[:8] != b"OFFPK01\0": raise SystemExit("Input does not contain embedded OFF archive")
    offset,size=struct.unpack("<II",footer[8:])
    if offset<36 or size<=0 or offset+size != len(data)-16: raise SystemExit("Invalid embedded OFF archive bounds")
    with zipfile.ZipFile(io.BytesIO(data[offset:offset+size])) as z:
        bad=z.testzip()
        if bad: raise SystemExit(f"Embedded OFF archive CRC failure: {bad}")
        return z.read("OFF.fr/FaceSet/le batteur2.png")

def main():
    ap=argparse.ArgumentParser()
    ap.add_argument("--app",required=True,type=Path)
    ap.add_argument("--banner-studio",required=True,type=Path)
    ap.add_argument("--animation",required=True,type=Path)
    ap.add_argument("--jingle",required=True,type=Path)
    ap.add_argument("--icon",type=Path,help="use the exact supplied 48x48 Zacharie icon PNG")
    ap.add_argument("--output",required=True,type=Path)
    a=ap.parse_args()
    if a.icon:
        icon=Image.open(a.icon).convert("RGBA")
        if icon.size != (48,48): raise SystemExit(f"Expected 48x48 supplied Zacharie icon, got {icon.size}")
    else:
        faces=Image.open(io.BytesIO(face_set(a.app))).convert("RGBA")
        if faces.size != (192,192): raise SystemExit(f"Unexpected OFF FaceSet dimensions: {faces.size}")
        icon=faces.crop((144,48,192,96))
    sys.path.insert(0,str(a.banner_studio.resolve()))
    from bnrkit import project,container
    with tempfile.TemporaryDirectory(prefix="off-bnr-") as td:
        work=Path(td); icon_path=work/"OFF-icon.png"; icon_out=a.output.with_name("OFF-aShop-icon.png")
        icon.save(icon_path,format="PNG",optimize=True); icon.save(icon_out,format="PNG",optimize=True)
        if icon_out.stat().st_size>16*1024: raise SystemExit("48x48 OFF icon exceeds 16 KiB")
        gif=Image.open(a.animation)
        if gif.format!="GIF" or gif.size!=(400,240): raise SystemExit(f"Expected supplied 400x240 GIF, got {gif.format} {gif.size}")
        paths=[]; durations=[]
        for i in range(gif.n_frames):
            gif.seek(i)
            frame=ImageOps.pad(gif.convert("RGBA"),(220,132),method=Image.Resampling.LANCZOS,color=(0,0,0,0))
            p=work/f"frame_{i:02d}.png"; frame.save(p,optimize=True); paths.append(p)
            durations.append(max(20,int(gif.info.get("duration",100))))
        gif.close()
        if not 2<=len(paths)<=48: raise SystemExit(f"Unsupported supplied GIF frame count: {len(paths)}")
        total=sum(durations)/1000.0; steps=len(paths); speed=360.0/total
        radius=1.0/(2.0*math.sin(math.pi/steps))
        p=project.default_project()
        p["title"]="OFF"; p["author"]="OFF"
        p["texture"]={"max_size":256,"format":"i8","dither":True}
        p["mesh"]={"position_bits":12}
        p["view"]={"auto":False,"pitch":0.0,"yaw":0.0,"fov":17.0,"background_top":[0,0,0],"background":[0,0,0],"opaque":True,"eye":[0.0,0.0,radius+2.0],"target":[0.0,0.0,0.0]}
        p["sky"]={"path":"","scroll_u":0.0,"scroll_v":0.0,"strength":255,"size":64,"format":"i8"}
        p["bloom"]={"enabled":False,"intensity":1.0,"radius":6.0}
        p["image"]={"path":"","screen":"top","x":0,"y":0,"scale":1.0,"format":"auto"}
        p["icon"]={"path":str(icon_path.resolve()),"format":"auto","animation":True}
        p["jingle"]={"source":str(a.jingle.resolve()),"codec":"ima","rate":22050,"channels":1,"max_seconds":15.0,"normalise":False,"trim":False,"loop":False}
        anchor=project.default_node("OFF supplied animation",project.ANCHOR); anchor["spin"]=[0.0,speed,0.0]
        nodes=[anchor]
        for i,path in enumerate(paths):
            angle=-2.0*math.pi*i/steps
            n=project.default_node(f"frame{i:02d}",project.IMAGE+str(path))
            n["size"]=1.0; n["parent"]="OFF supplied animation"
            n["offset"]=[radius*math.sin(angle),0.0,radius*math.cos(angle)]
            n["rotation"]=[0.0,math.degrees(angle),0.0]; n["scale"]=[1.0,1.03,1.0]
            n["follow_rotation"]=True; n["unlit"]=True; nodes.append(n)
        p["nodes"]=nodes; a.output.parent.mkdir(parents=True,exist_ok=True)
        blob=None
        for fmt,cap in (("i8",256),("i4",256),("i8",128)):
            p["texture"]["format"]=fmt; p["texture"]["max_size"]=cap
            blob,_=project.build_file(p,str(a.output),cache=project.Cache())
            if len(blob)<=1024*1024: break
        if blob is None or len(blob)>1024*1024: raise SystemExit(f"BNR exceeds 1 MiB: {len(blob):,} bytes")
        parsed=container.read(blob)
        if not parsed.icon or len(parsed.nodes)!=steps+1 or not parsed.jingle: raise SystemExit("BNR failed icon/animation/audio validation")
        if abs(parsed.jingle.seconds()-15.0)>0.1: raise SystemExit(f"Pepper Steak jingle duration changed: {parsed.jingle.seconds():.2f}s")
        print(f"Built AuroraOS BNR v3: {len(blob):,} bytes; {steps} supplied GIF frames; {parsed.jingle.seconds():.2f}s supplied jingle")
        print(f"Extracted Zacharie 48x48 icon from OFF.zip: {icon_out.stat().st_size:,} bytes")
if __name__=="__main__": main()
