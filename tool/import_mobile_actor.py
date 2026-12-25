"""Convert one user-owned mobile pedestrian/vehicle to local DFF/TXD test files.

Requires a separate DragonFF checkout. Complete original atomic references and
all material textures are required. No assets are distributed.
"""
import argparse, math, re, struct, sys
from pathlib import Path
from mobile_texture_records import load_texture_index, read_base_pixels

parser=argparse.ArgumentParser(description=__doc__)
parser.add_argument("--models-img",type=Path,required=True)
parser.add_argument("--textures-bin",type=Path,required=True)
parser.add_argument("--shared-textures-bin",type=Path,action="append",default=[])
parser.add_argument("--dragonff-dir",type=Path,required=True)
parser.add_argument("--model",required=True)
pose_mode=parser.add_mutually_exclusive_group()
pose_mode.add_argument("--static-bind-pose",action="store_true",help="explicitly omit skin animation for a static pedestrian test")
pose_mode.add_argument("--preserve-skin",action="store_true",help="export original skeleton and normalized skin weights for ANP3 animation")
parser.add_argument("--output",type=Path,required=True)
args=parser.parse_args()
name=args.model.lower()
if not re.fullmatch(r"[a-z0-9_()\-]{1,20}",name):parser.error("invalid model name")
out=args.output
if out.exists() and (not out.is_dir() or any(out.iterdir())):parser.error("output must be new or empty")
sys.path.insert(0,str(args.dragonff_dir.resolve()))
from gtaLib.dff import dff,Vector,Matrix,Frame,Sphere
from mobile_actor_pose import bake_static_pedestrian
with args.models_img.open("rb") as f:
 header=f.read(8)
 if header[:4]!=b"VER2":raise ValueError("unsupported IMG archive")
 count=struct.unpack_from("<I",header,4)[0]
 if count>262144:raise ValueError("IMG directory exceeds limit")
 entries=[struct.unpack("<IHH24s",f.read(32)) for _ in range(count)]
 matches=[e for e in entries if e[3].split(b"\0")[0].decode("ascii").lower()==name+".dff"]
 if len(matches)!=1:raise ValueError("model missing or ambiguous")
 offset,streaming,stored,_=matches[0]
 start=offset*2048;length=(stored or streaming)*2048
 if start<8+count*32 or length<=0 or length>64*1024*1024 or start+length>args.models_img.stat().st_size:raise ValueError("invalid IMG model range")
 f.seek(start);raw=f.read(length)
if raw[:4]!=b"\x10\0\0\0" or len(raw)<28:raise ValueError("missing RenderWare clump")
declared=struct.unpack_from("<I",raw,24)[0]
obj=dff();obj.load_memory(raw[:12+struct.unpack_from("<I",raw,4)[0]])
if len(obj.clumps)!=1 or not 0<declared<=256:raise ValueError("unsupported clump")
c=obj.clumps[0]
if len(c.atomic_list)!=declared or any(not 0<=a.geometry<len(c.geometry_list) or not 0<=a.frame<len(c.frame_list) for a in c.atomic_list):
    raise ValueError("original atomic links incomplete")
if args.static_bind_pose and any("skin" in g.extensions for g in c.geometry_list):
    bake_static_pedestrian(c,Vector,Matrix,Frame,Sphere)
texture_names=set()
for g in c.geometry_list:
    if "skin" in g.extensions:
        if not args.preserve_skin:raise ValueError("skinned model needs explicit pose mode")
        skin=g.extensions["skin"]
        weights=[]
        for row in skin.vertex_bone_weights:
            if any(not math.isfinite(w) or w<0 for w in row) or sum(row)<=0:
                raise ValueError("invalid original skin weights")
            weights.append(tuple(w/sum(row) for w in row))
        skin.vertex_bone_weights=weights
    g.triangles=g.triangles or list(g.extensions.get("mat_split",[]))
    if not g.vertices or not g.triangles or not all(0<=i<len(g.vertices) for tri in g.triangles for i in (tri.a,tri.b,tri.c)):
        raise ValueError("invalid geometry")
    if not all(math.isfinite(v) for point in g.vertices for v in point):raise ValueError("nonfinite vertex")
    texture_names.update(x.name.lower() for material in g.materials for x in material.textures if x.name)
    g.export_flags["exclude_geo_faces"]=False
    g.export_flags["export_normals"]=bool(g.normals)
    for key in ("mat_split","breakable_model"):g.extensions.pop(key,None)
sources={}
for path in [args.textures_bin,*args.shared_textures_bin]:
    index,_=load_texture_index(path)
    for key,record in index.items():sources.setdefault(key,(path,record))
missing=texture_names-sources.keys()
if missing:raise ValueError("missing original material textures: "+", ".join(sorted(missing)))
def chunk(typ,data):return struct.pack("<III",typ,len(data),0x1803ffff)+data
records=[]
for key in sorted(texture_names):
    path,r=sources[key]
    if len(key.encode())>31:raise ValueError("texture name too long")
    with path.open("rb") as f:pixels=read_base_pixels(f,r)
    fmt=0x31545844 if r.block_bytes==8 else 0x35545844
    rec=struct.pack("<II32s32sIIHHBBBBI",9,0,key.encode(),b"",0,fmt,r.width,r.height,16,1,4,8,len(pixels))+pixels
    records.append(chunk(0x15,chunk(1,rec)+chunk(3,b"")))
txd=chunk(0x16,chunk(1,struct.pack("<HH",len(records),0))+b"".join(records)+chunk(3,b""))
out.mkdir(parents=True,exist_ok=True)
(out/(name+".dff")).write_bytes(obj.write_memory(0x36003))
(out/(name+".txd")).write_bytes(txd)
print("Converted",name,"with",declared,"original atomics and",len(records),"original textures")
