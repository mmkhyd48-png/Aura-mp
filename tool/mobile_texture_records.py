"""Read unencrypted RSC1 texture data from local, user-supplied cache files.

Supports raw and escape-marker run-length encoded BC1/BC3 mip blocks.
Unsupported or ambiguous layouts are deliberately omitted; no keys or
protected archive unpacking are implemented.
"""
from dataclasses import dataclass
from collections import defaultdict, Counter
import re
import struct

MAX_DIM = 4096

@dataclass(frozen=True)
class TextureRecord:
    width: int
    height: int
    offset: int
    encoded_bytes: int
    marker: int
    block_bytes: int
    decoded_bytes: int

    @property
    def base_bytes(self):
        return ((self.width+3)//4)*((self.height+3)//4)*self.block_bytes

def decode_block_runs(data, marker, block_bytes, limit):
    if marker < 0 or marker > 255 or block_bytes not in (8,16):
        return None
    if not marker:
        return data if len(data)%block_bytes==0 and len(data)<=limit else None
    out=bytearray()
    i=0
    while i<len(data):
        count=1
        if data[i]==marker:
            if i+2>len(data):return None
            count=data[i+1]
            i+=2
            if count==0:return None
        if i+block_bytes>len(data) or len(out)+count*block_bytes>limit:
            return None
        out.extend(data[i:i+block_bytes]*count)
        i+=block_bytes
    return bytes(out)

def choose_layout(data, marker, w, h):
    if not (0<w<=MAX_DIM and 0<h<=MAX_DIM):return None
    choices=[]
    for block_bytes in (8,16):
        base=((w+3)//4)*((h+3)//4)*block_bytes
        full=sum(max(1,(max(1,w>>k)+3)//4)*max(1,(max(1,h>>k)+3)//4)*block_bytes
                 for k in range(max(w,h).bit_length()))
        decoded=decode_block_runs(data,marker,block_bytes,full)
        if decoded is not None and len(decoded) in (base,full):
            choices.append((block_bytes,len(decoded)))
    return choices[0] if len(choices)==1 else None

def read_base_pixels(stream, record):
    stream.seek(record.offset)
    data=stream.read(record.encoded_bytes)
    if len(data)!=record.encoded_bytes:raise ValueError("truncated texture record")
    decoded=decode_block_runs(data,record.marker,record.block_bytes,record.decoded_bytes)
    if decoded is None or len(decoded)!=record.decoded_bytes:
        raise ValueError("invalid texture record on read")
    return decoded[:record.base_bytes]

def load_texture_index(path):
    direct=defaultdict(set)
    aliases=defaultdict(set)
    stats=Counter()
    size=path.stat().st_size
    with path.open("rb") as f:
        h=struct.unpack("<16I",f.read(64))
        if h[0]!=0x31435352 or h[3]!=size or h[4]>100000:
            raise ValueError("unsupported RSC1 archive")
        count=h[4]
        for pos,length in ((h[6],h[7]),(h[9],h[10]),(h[12],h[13])):
            if pos<64 or pos+length>size:raise ValueError("RSC1 table outside archive")
        if h[10]!=(count+1)*4 or h[7]>16*1024*1024:
            raise ValueError("invalid RSC1 table sizes")
        f.seek(h[6])
        lines=f.read(h[7]).decode("utf-8").splitlines()
        if len(lines)!=count+1:raise ValueError("texture metadata count mismatch")
        f.seek(h[9])
        offsets=struct.unpack("<"+"I"*(count+1),f.read(h[10]))
        if offsets[0]!=h[13]:raise ValueError("texture data size mismatch")
        for i,line in enumerate(lines[1:]):
            offset=offsets[i+1]
            if offset==0xffffffff:
                m=re.match(r'"([^"]+)"\s+"affiliate=([^"]+)"',line)
                if m:aliases[m[1].lower()].add(m[2].lower())
                stats["affiliate_entries"]+=1
                continue
            m=re.match(r'"([^"]+)" width=(\d+) height=(\d+)',line)
            pos=h[12]+offset
            if not m or pos+16>h[12]+h[13]:
                stats["unsupported"]+=1;continue
            f.seek(pos)
            _,w,hh,length,marker=struct.unpack("<IHHII",f.read(16))
            height=hh&0x7fff
            if (w,height)!=(int(m[2]),int(m[3])) or length<4 or pos+12+length>h[12]+h[13] or length>64*1024*1024:
                stats["unsupported"]+=1;continue
            body=f.read(length-4)
            layout=choose_layout(body,marker,w,height)
            if layout is None:
                stats["unsupported"]+=1;continue
            block_bytes,decoded_bytes=layout
            direct[m[1].lower()].add(TextureRecord(w,height,pos+16,length-4,marker,block_bytes,decoded_bytes))
            stats["rle_records" if marker else "raw_records"]+=1
    # Only explicit aliases; reject conflicting duplicate names/cycles.
    resolved={}
    def resolve(name,visited):
        if name in resolved:return resolved[name]
        if name in visited or len(visited)>32:return None
        options=set(direct.get(name,()))
        for target in aliases.get(name,()):
            record=resolve(target,visited|{name})
            if record is None:return None
            options.add(record)
        if len(options)!=1:return None
        record=next(iter(options))
        resolved[name]=record
        return record
    for name in set(direct)|set(aliases):
        resolve(name,set())
    stats["resolved_names"]=len(resolved)
    stats["resolved_affiliate_names"]=sum(name in resolved for name in aliases)
    stats["ambiguous_or_unresolved_names"]=len((set(direct)|set(aliases))-set(resolved))
    return resolved,stats
