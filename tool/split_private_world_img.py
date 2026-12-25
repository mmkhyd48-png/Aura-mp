"""Split a privately converted IMG into independent valid stream archives.

No payload is recompressed or altered. Aura's native discovery reads multiple
IMG archives. Designed to keep owner-only ZIP transport parts below a size cap.
"""
import argparse
import math
import struct
from pathlib import Path
import shutil

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--input',type=Path,required=True)
    p.add_argument('--output',type=Path,required=True)
    p.add_argument('--parts',type=int,default=2,choices=(2,3,4))
    a=p.parse_args()
    if a.output.exists() and (not a.output.is_dir() or any(a.output.iterdir())):p.error('output must be new or empty')
    a.output.mkdir(parents=True,exist_ok=True)
    src=a.input/'section.img'
    with src.open('rb') as f:
        head=f.read(8);assert head[:4]==b'VER2'
        count=struct.unpack_from('<I',head,4)[0]
        if not 0<count<=262144:raise ValueError('invalid IMG count')
        entries=[struct.unpack('<IHH24s',f.read(32)) for _ in range(count)]
        groups=[[] for _ in range(a.parts)]
        # Group zero also carries the non-IMG metadata, private peds and
        # vehicles; initial weight balances transport across archives.
        other=sum(p.stat().st_size for p in a.input.rglob('*') if p.is_file() and p!=src)
        used=[other]+[0]*(a.parts-1)
        for entry in sorted(entries,key=lambda e:-(e[2] or e[1])):
            off,s,stored,name=entry;n=stored or s
            if n<=0 or off*2048<8+count*32 or (off+n)*2048>src.stat().st_size:
                raise ValueError('invalid original entry range')
            group=min(range(a.parts),key=lambda i:used[i]);groups[group].append(entry);used[group]+=n*2048
        for i,group in enumerate(groups):
            header=bytearray(b'VER2'+struct.pack('<I',len(group)))
            offset=math.ceil((8+32*len(group))/2048)
            for _,s,stored,name in group:
                n=stored or s;header.extend(struct.pack('<IHH24s',offset,n,0,name));offset+=n
            header.extend(b'\0'*((-len(header))%2048))
            with (a.output/f'world_{i+1}.img').open('wb') as out:
                out.write(header)
                for off,s,stored,name in group:
                    f.seek(off*2048);raw=f.read((stored or s)*2048)
                    if len(raw)!=(stored or s)*2048:raise ValueError('truncated original entry')
                    out.write(raw)
    for item in a.input.iterdir():
        if item.name=='section.img':continue
        if item.is_symlink():raise ValueError('unexpected symlink')
        if item.is_file():shutil.copy2(item,a.output/item.name)
        elif item.is_dir():shutil.copytree(item,a.output/item.name)
    print('Private split IMG payload counts:',[len(g) for g in groups])
if __name__=='__main__':main()
