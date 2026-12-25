"""Extract one original ANP3 animation bank from a private user-owned IMG."""
import argparse
from pathlib import Path
import re
import struct

def bank_from_img(img, bank):
    if not re.fullmatch(r"[a-zA-Z0-9_()-]{1,20}\.ifp",bank):
        raise ValueError("invalid bank name")
    with img.open("rb") as f:
        header=f.read(8)
        if len(header)!=8 or header[:4]!=b"VER2":raise ValueError("unsupported IMG")
        n=struct.unpack_from("<I",header,4)[0]
        if n>262144:raise ValueError("oversized IMG directory")
        rows=[]
        for i in range(n):
            entry=f.read(32)
            if len(entry)!=32:raise ValueError("truncated IMG directory")
            offset,size,stored,name=struct.unpack("<IHH24s",entry)
            if name.split(b"\0")[0].lower()==bank.lower().encode():
                rows.append((offset*2048,(stored or size)*2048))
        if len(rows)!=1:raise ValueError("missing or ambiguous IFP bank")
        offset,length=rows[0]
        if offset<8+32*n or not 36<=length<=16*1024*1024 or offset+length>img.stat().st_size:
            raise ValueError("invalid animation bank range")
        f.seek(offset);raw=f.read(length)
    if raw[:4]!=b"ANP3":raise ValueError("unsupported animation bank format")
    p=36;names=set()
    count=struct.unpack_from("<I",raw,32)[0]
    if count>4096:raise ValueError("animation count exceeds limit")
    for _ in range(count):
        if p+36>len(raw):raise ValueError("truncated animation")
        name=raw[p:p+24].split(b"\0")[0].decode("ascii").lower()
        seq=struct.unpack_from("<I",raw,p+24)[0];p+=36
        if not name or name in names or seq>256:raise ValueError("invalid animation metadata")
        names.add(name)
        for _ in range(seq):
            if p+36>len(raw):raise ValueError("truncated animation sequence")
            typ,frames=struct.unpack_from("<II",raw,p+24);p+=36
            if typ not in (3,4):raise ValueError("unsupported key format")
            p+=frames*(16 if typ==4 else 10)
            if p>len(raw):raise ValueError("truncated animation keys")
    return raw[:p],names

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--models-img",type=Path,required=True)
    parser.add_argument("--bank",required=True)
    parser.add_argument("--output",type=Path,required=True)
    parser.add_argument("--idle",required=True)
    parser.add_argument("--walk",required=True)
    parser.add_argument("--sprint",required=True)
    parser.add_argument("--root-bone",type=int,default=0)
    args=parser.parse_args()
    if not 0<=args.root_bone<=65535:parser.error("root bone out of range")
    raw,names=bank_from_img(args.models_img,args.bank)
    roles={r:getattr(args,r) for r in ("idle","walk","sprint")}
    if any(v.lower() not in names for v in roles.values()):parser.error("selected animation absent from local bank")
    if any(not re.fullmatch(r"[a-zA-Z0-9_ -]{1,24}",v) for v in roles.values()):parser.error("invalid animation name")
    sidecar=Path(str(args.output)+".locomotion")
    if args.output.exists() or sidecar.exists():parser.error("choose new output path")
    args.output.parent.mkdir(parents=True,exist_ok=True)
    args.output.write_bytes(raw)
    sidecar.write_text("".join(f"{k}={v}\n" for k,v in roles.items())+f"root={args.root_bone}\n")
    print("Extracted original ANP3 bank and explicit locomotion mapping; do not redistribute.")

if __name__=="__main__":main()
