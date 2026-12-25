"""Repair stale outer chunk lengths in original mobile clumps.

Only complete, uniquely bounded original geometry and atomic chunks qualify.
No geometry, texture, frame, or atomic binding is synthesized.
Vehicles use the existing shrink-only rule; known world model containers may
have expanded payloads while retaining the shorter original outer lengths.
"""
import struct

def repair_vehicle_container(raw):
    return _repair_container(raw,False)

def repair_world_container(raw):
    return _repair_container(raw,True)

def _repair_container(raw,allow_expansion):
    if len(raw)<28 or raw[:4]!=b"\x10\0\0\0":raise ValueError("invalid vehicle clump")
    version=raw[8:12]
    def scan(typ,struct_size):
        sig=struct.pack("<I",typ);start=0;hits=[]
        while True:
            pos=raw.find(sig,start);start=pos+1
            if pos<0:break
            if (pos+28<=len(raw) and raw[pos+8:pos+12]==version and
                raw[pos+12:pos+16]==b"\x01\0\0\0" and raw[pos+20:pos+24]==version and
                struct.unpack_from("<I",raw,pos+16)[0]==struct_size):
                hits.append(pos)
        return hits
    lists=scan(0x1a,4);geos=scan(0xf,40);atoms=scan(0x14,16)
    if len(lists)!=1 or not geos or not atoms:raise ValueError("ambiguous original chunk table")
    start=lists[0];geometry_count=struct.unpack_from("<I",raw,start+24)[0]
    atomic_count=struct.unpack_from("<I",raw,24)[0]
    if (not 0<geometry_count<=256 or geometry_count!=len(geos) or
        not 0<atomic_count<=256 or atomic_count!=len(atoms) or
        geos[0]!=start+28 or geos[-1]>=atoms[0]):
        raise ValueError("incomplete original vehicle chunk table")
    out=bytearray(raw)
    for pos,end in zip(geos,geos[1:]+atoms[:1]):
        actual=end-pos-12;old=struct.unpack_from("<I",raw,pos+4)[0]
        if (old<40 or actual<40 or actual>64*1024*1024 or
            (actual>old and (not allow_expansion or actual>old*8))):
            raise ValueError("invalid original geometry boundary")
        struct.pack_into("<I",out,pos+4,actual)
    for i,at in enumerate(atoms):
        if at+40>len(raw):raise ValueError("truncated original atomic")
        size=struct.unpack_from("<I",raw,at+4)[0]
        frame,geometry,flags,_=struct.unpack_from("<4I",raw,at+24)
        end=at+12+size
        if size<28 or end>len(raw) or geometry>=geometry_count or frame>=65536:
            raise ValueError("invalid original atomic link")
        if i+1<len(atoms) and end!=atoms[i+1]:
            raise ValueError("noncontiguous original atomic table")
    last=atoms[-1]+12+struct.unpack_from("<I",raw,atoms[-1]+4)[0]
    struct.pack_into("<I",out,start+4,atoms[0]-start-12)
    struct.pack_into("<I",out,4,last-12)
    return bytes(out[:last])
