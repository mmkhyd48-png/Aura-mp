"""Private bulk vehicle import from original user-provided mobile data."""
from pathlib import Path
from contextlib import ExitStack
import argparse,collections,json,math,struct,sys,re,signal
from mobile_texture_records import load_texture_index,read_base_pixels
from mobile_vehicle_container import repair_vehicle_container

def chunk(typ,data):return struct.pack("<III",typ,len(data),0x1803ffff)+data

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--models-img",type=Path,required=True)
    p.add_argument("--textures-bin",type=Path,required=True)
    p.add_argument("--shared-textures-bin",type=Path,action="append",default=[])
    p.add_argument("--vehicles-ide",type=Path,required=True)
    p.add_argument("--dragonff-dir",type=Path,required=True)
    p.add_argument("--output",type=Path,required=True)
    a=p.parse_args()
    if a.output.exists() and (not a.output.is_dir() or any(a.output.iterdir())):p.error("output must be new or empty")
    sys.path.insert(0,str(a.dragonff_dir.resolve()))
    from gtaLib.dff import dff
    sources={}
    for path in [a.textures_bin,*a.shared_textures_bin]:
        records,_=load_texture_index(path)
        for name,record in records.items():sources.setdefault(name,(path,record))
    definitions={}
    inside=False
    for raw in a.vehicles_ide.read_text(encoding="latin1").splitlines():
        line=raw.split("#",1)[0].strip()
        if not line:continue
        if line.lower()=="cars":inside=True;continue
        if line.lower()=="end":inside=False;continue
        if not inside:continue
        fields=[x.strip() for x in line.split(",")]
        if len(fields)<7:continue
        try:mid=int(fields[0]);name=fields[1].lower()
        except ValueError:continue
        if 400<=mid<=611 and re.fullmatch(r"[a-z0-9_()\-+]{1,20}",name):
            if mid in definitions:raise ValueError("ambiguous original vehicle ID")
            definitions[mid]=(name,fields)
    if not definitions:p.error("No original vehicle definitions")
    assets={};accepted=[];failed={}
    def timeout(*_):raise TimeoutError("vehicle conversion timeout")
    if hasattr(signal,"SIGALRM"):signal.signal(signal.SIGALRM,timeout)
    with ExitStack() as stack:
        f=stack.enter_context(a.models_img.open("rb"))
        h=f.read(8)
        if len(h)!=8 or h[:4]!=b"VER2":raise ValueError("unsupported IMG")
        count=struct.unpack_from("<I",h,4)[0]
        if count>262144:raise ValueError("IMG directory exceeds limit")
        entries=collections.defaultdict(list)
        for _ in range(count):
            row=f.read(32)
            if len(row)!=32:raise ValueError("truncated IMG table")
            o,s,stored,name=struct.unpack("<IHH24s",row)
            entries[name.split(b"\0")[0].decode("ascii","replace").lower()].append((o,s,stored))
        tex={source:stack.enter_context(source.open("rb")) for source in {v[0] for v in sources.values()}}
        for mid,(name,fields) in sorted(definitions.items()):
            try:
                if hasattr(signal,"alarm"):signal.alarm(4)
                if name+".dff" not in assets:
                    rows=entries[name+".dff"]
                    if len(rows)!=1:raise ValueError("original geometry missing/ambiguous")
                    o,s,stored=rows[0];start=o*2048;length=(stored or s)*2048
                    if start<8+count*32 or not 28<=length<=64*1024*1024 or start+length>a.models_img.stat().st_size:raise ValueError("invalid archive range")
                    f.seek(start);raw=f.read(length)
                    if raw[:4]!=b"\x10\0\0\0":raise ValueError("invalid clump")
                    size=struct.unpack_from("<I",raw,4)[0]+12
                    declared=struct.unpack_from("<I",raw,24)[0]
                    if not 0<declared<=256:raise ValueError("invalid clump atomic count")
                    # Mobile compression can retain a pre-compression clump size.
                    # Never read beyond the IMG entry; require all declared atomics.
                    obj=dff()
                    try:obj.load_memory(raw[:size])
                    except Exception:obj=dff()
                    if len(obj.clumps)!=1 or len(obj.clumps[0].atomic_list)!=declared:
                        obj=dff();obj.load_memory(repair_vehicle_container(raw))
                    if len(obj.clumps)!=1:raise ValueError("unsupported vehicle clump")
                    c=obj.clumps[0]
                    if len(c.atomic_list)!=declared or any(not 0<=x.frame<len(c.frame_list) or not 0<=x.geometry<len(c.geometry_list) for x in c.atomic_list):raise ValueError("incomplete original atomics")
                    names=set()
                    for g in c.geometry_list:
                        if "skin" in g.extensions:raise ValueError("unexpected vehicle skin")
                        g.triangles=g.triangles or list(g.extensions.get("mat_split",[]))
                        if not g.vertices or not g.triangles or not all(0<=i<len(g.vertices) for tri in g.triangles for i in (tri.a,tri.b,tri.c)):raise ValueError("invalid vehicle mesh")
                        if not all(math.isfinite(v) for xyz in g.vertices for v in xyz):raise ValueError("nonfinite vehicle mesh")
                        names.update(t.name.lower() for m in g.materials for t in m.textures if t.name)
                        g.export_flags["exclude_geo_faces"]=False;g.export_flags["export_normals"]=bool(g.normals)
                        for key in ("mat_split","breakable_model"):g.extensions.pop(key,None)
                    if names-sources.keys():raise ValueError("missing original material textures")
                    records=[]
                    for name2 in sorted(names):
                        source,record=sources[name2]
                        if len(name2.encode())>31:raise ValueError("texture name too long")
                        pixels=read_base_pixels(tex[source],record)
                        fmt=0x31545844 if record.block_bytes==8 else 0x35545844
                        body=struct.pack("<II32s32sIIHHBBBBI",9,0,name2.encode(),b"",0,fmt,record.width,record.height,16,1,4,8,len(pixels))+pixels
                        records.append(chunk(0x15,chunk(1,body)+chunk(3,b"")))
                    assets[name+".dff"]=obj.write_memory(0x36003)
                    assets[name+".txd"]=chunk(0x16,chunk(1,struct.pack("<HH",len(records),0))+b"".join(records)+chunk(3,b""))
                fields[2]=name
                accepted.append((mid,fields))
            except Exception as e:
                failed[str(mid)]={"model":name,"error":str(e)}
                assets.pop(name+".dff",None);assets.pop(name+".txd",None)
            finally:
                if hasattr(signal,"alarm"):signal.alarm(0)
    if not accepted:raise ValueError("No original vehicle converted")
    a.output.mkdir(parents=True,exist_ok=True)
    offset=math.ceil((8+32*len(assets))/2048);directory=bytearray(b"VER2"+struct.pack("<I",len(assets)))
    for name,data in assets.items():
        sectors=math.ceil(len(data)/2048);directory.extend(struct.pack("<IHH24s",offset,sectors,0,name.encode()));offset+=sectors
    directory.extend(bytes((-len(directory))%2048))
    with (a.output/"vehicles.img").open("wb") as f:
        f.write(directory)
        for data in assets.values():f.write(data);f.write(bytes((-len(data))%2048))
    (a.output/"vehicles.ide").write_text("cars\n"+"".join(", ".join(fields)+"\n" for _,fields in accepted)+"end\n")
    (a.output/"vehicle_import_report.json").write_text(json.dumps({"accepted":len(accepted),"failed":failed},indent=2)+"\n")
    print(f"Converted {len(accepted)} original vehicle IDs; {len(failed)} failed. Private asset data only.")

if __name__=="__main__":main()
