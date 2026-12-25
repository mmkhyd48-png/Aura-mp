"""Deduplicate byte-identical texture dictionaries in a privately imported world.

Every geometry, collision, placement and texture byte remains original to the
user-provided converted pack. Only redundant IMG directory entries and the
IDE's dictionary reference are changed. Never publish generated game assets.
"""
import argparse
import hashlib
import json
import math
import shutil
import struct
from pathlib import Path

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--input',type=Path,required=True)
    p.add_argument('--output',type=Path,required=True)
    a=p.parse_args()
    if a.output.exists() and (not a.output.is_dir() or any(a.output.iterdir())):p.error('output must be new or empty')
    a.output.mkdir(parents=True,exist_ok=True)
    mappings={};canonical={};accepted=[];dedup=0;source=a.input/'section.img'
    with source.open('rb') as f:
        header=f.read(8)
        if len(header)!=8 or header[:4]!=b'VER2':raise ValueError('not a generated IMG v2 pack')
        count=struct.unpack_from('<I',header,4)[0]
        if not 0<count<=262144:raise ValueError('invalid IMG count')
        entries=[struct.unpack('<IHH24s',f.read(32)) for _ in range(count)]
        def payload(entry):
            off,stream,stored,_=entry
            length=(stored or stream)*2048
            if off*2048<8+count*32 or length<12 or length>64*1024*1024 or off*2048+length>source.stat().st_size:
                raise ValueError('invalid IMG entry range')
            f.seek(off*2048);raw=f.read(length)
            if len(raw)!=length:raise ValueError('truncated IMG entry')
            return raw
        for entry in entries:
            name=entry[3].split(b'\0')[0].decode('ascii').lower()
            if not name.endswith('.txd'):accepted.append(entry);continue
            raw=payload(entry)
            typ,n,_=struct.unpack_from('<III',raw)
            if typ!=0x16 or n+12>len(raw):raise ValueError('invalid generated TXD')
            key=hashlib.sha256(raw[:n+12]).digest()
            if key in canonical:
                previous,previous_name=canonical[key]
                reference=payload(previous)
                if reference[:n+12]!=raw[:n+12]:raise ValueError('unexpected texture digest collision')
                mappings[name[:-4]]=previous_name[:-4]
                dedup+=len(raw)
            else:
                canonical[key]=(entry,name);accepted.append(entry)
        offset=math.ceil((8+32*len(accepted))/2048)
        directory=bytearray(b'VER2'+struct.pack('<I',len(accepted)))
        for _,stream,stored,name in accepted:
            n=stored or stream;directory.extend(struct.pack('<IHH24s',offset,n,0,name));offset+=n
        directory.extend(b'\0'*((-len(directory))%2048))
        with (a.output/'section.img').open('wb') as out:
            out.write(directory)
            for entry in accepted:out.write(payload(entry))
    replaced=0;rows=[]
    for line in (a.input/'section.ide').read_text().splitlines():
        if ',' in line:
            values=[v.strip() for v in line.split(',')]
            if len(values)>=3 and values[2].lower() in mappings:
                values[2]=mappings[values[2].lower()];line=', '.join(values);replaced+=1
        rows.append(line)
    (a.output/'section.ide').write_text('\n'.join(rows)+'\n')
    for item in a.input.iterdir():
        if item.name in {'section.ide','section.img'}:continue
        if item.is_symlink():raise ValueError('unexpected symlink in private import')
        if item.is_file():shutil.copy2(item,a.output/item.name)
        elif item.is_dir():shutil.copytree(item,a.output/item.name)
    stats={'redundant_dictionaries':len(mappings),'rewritten_ide_rows':replaced,'sector_bytes_saved':dedup}
    (a.output/'compaction_report.json').write_text(json.dumps(stats,indent=2)+'\n')
    print(json.dumps(stats))
if __name__=='__main__':main()
