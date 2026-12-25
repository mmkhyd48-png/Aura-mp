"""Offline, partial outdoor GTA SA test import from user-supplied mobile game data.

Requires a separately installed DragonFF checkout (GPLv3); no game data or
DragonFF code is bundled. Supports raw and run-length encoded BC1/BC3 records and static DFF conversions with verified mesh/frame references. Never upload the generated asset files.
"""
from pathlib import Path
import argparse,struct,collections,re,math,json,sys,signal
from contextlib import ExitStack

parser=argparse.ArgumentParser(description=__doc__)
parser.add_argument("--models-img", type=Path, required=True)
parser.add_argument("--textures-bin", type=Path, required=True)
parser.add_argument("--shared-textures-bin", type=Path, action="append", default=[], help="additional original local texture banks, used only for names missing in primary")
parser.add_argument("--data-dir", type=Path, required=True, help="extracted original GTA SA data folder")
parser.add_argument("--dragonff-dir", type=Path, required=True, help="separate DragonFF source checkout")
parser.add_argument("--output", type=Path, required=True, help="new empty output directory")
parser.add_argument("--region", choices=("los-santos","all"), default="los-santos", help="outdoor region selection")
parser.add_argument("--include-backup-only", action="store_true", help="include original-backup IDs with no independent COL ID; report these separately")
parser.add_argument("--include-environment", action="store_true", help="copy original private timecyc.dat, water.dat, handling.cfg and carcols.dat when available")
areas=parser.add_mutually_exclusive_group()
areas.add_argument("--include-interiors",action="store_true",help="also include verified original nonzero interior placements")
areas.add_argument("--interiors-only",action="store_true",help="only import original nonzero interior placements")
args=parser.parse_args()
q,t,backup,out=(p.resolve() for p in (args.models_img,args.textures_bin,args.data_dir,args.output))
if out.exists() and (not out.is_dir() or any(out.iterdir())):
    parser.error("output must be a new or empty directory")
if not q.is_file() or not t.is_file() or not (backup/"maps"/"LA").is_dir() or not (args.dragonff_dir/"gtaLib"/"dff.py").is_file():
    parser.error("missing source IMG, texture archive, original data folder or DragonFF checkout")

def include_area(value):
    interior=value&255
    return interior!=0 if args.interiors_only else interior==0 or args.include_interiors

defs=collections.defaultdict(set)
for p in sorted(backup.rglob('*')):
 if not p.is_file() or p.suffix.lower()!='.ide':continue
 mode=''
 for raw in p.read_text(encoding='latin1').splitlines():
  line=raw.split('#',1)[0].strip()
  if not line:continue
  if ',' not in line:mode=line.lower();continue
  a=[x.strip() for x in line.split(',')]
  if mode not in {'objs','tobj','anim'} or len(a)<5:continue
  try:
   mid=int(a[0]);model=a[1].lower();dictionary=a[2].lower()
   if mode=='anim':distance=float(a[4])
   elif len(a)==(7 if mode=='tobj' else 5):distance=float(a[3])
   else:distance=max(float(x) for x in a[4:4+int(a[3])])
   if math.isfinite(distance) and distance>0:defs[mid].add((model,dictionary,distance))
  except (ValueError,IndexError):continue
defs={k:next(iter(v)) for k,v in defs.items() if len(v)==1}
from mobile_texture_records import load_texture_index, read_base_pixels
from mobile_vehicle_container import repair_world_container
tex, texture_stats=load_texture_index(t)
texture_source={name:t for name in tex}
shared_added=0
for source in args.shared_textures_bin:
 source=source.resolve()
 index,_=load_texture_index(source)
 for name,record in index.items():
  if name not in tex:
   tex[name]=record;texture_source[name]=source;shared_added+=1
print("texture index",dict(texture_stats),"shared-only names",shared_added,"original static ID definitions",len(defs))
rows=[]
for p in sorted((backup/'maps').rglob('*') if args.region=='all' else (backup/'maps'/'LA').glob('*')):
 if p.suffix.lower()!='.ipl':continue
 mode='';idx=0
 for raw in p.read_text(encoding='latin1').splitlines():
  line=raw.split('#',1)[0].strip()
  if not line:continue
  if ',' not in line:mode=line.lower();continue
  if mode!='inst':continue
  a=[x.strip() for x in line.split(',')]
  try:
   mid=int(a[0]);r=tuple(float(x) for x in a[3:10])+(mid,int(a[2]),int(a[10]) if len(a)>10 else -1)
   if defs.get(mid,('',))[0]==a[1].lower() and include_area(r[8]):rows.append((p.name.lower(),idx,r))
  except (ValueError,IndexError):pass
  idx+=1
with q.open('rb') as f:
 hh=f.read(8);assert hh[:4]==b'VER2';n=struct.unpack('<I',hh[4:])[0]
 entries={e[3].split(b'\0')[0].decode('ascii','replace').lower():e[:3] for e in [struct.unpack('<IHH24s',f.read(32)) for _ in range(n)]}
 def get(n):
  o,s,a=entries[n];f.seek(o*2048);return f.read((a or s)*2048)
 for name in entries:
  if (args.region=='all' or name.startswith(('lae','law','las','lan','lawn','lahills'))) and name.endswith('.ipl'):
   d=get(name)
   if d[:4]!=b'bnry':continue
   n=struct.unpack_from('<I',d,4)[0];off=struct.unpack_from('<I',d,28)[0]
   for i in range(n):
    if off+(i+1)*40>len(d):break
    row=struct.unpack_from('<7fiIi',d,off+i*40)
    if include_area(row[8]):rows.append((name,i,row))
 # Validate streaming IPL IDs against exact collision header IDs, and prioritize
 # the supplied archive's naming where the older data backup disagrees.
 by_name={v[0]:v for v in defs.values()}
 colids=collections.defaultdict(set)
 for name in entries:
  if not name.endswith('.col'):continue
  d=get(name);i=0
  while i+72<=len(d):
   tag,l,nm,mid=struct.unpack_from('<4sI22sH',d,i)
   if tag not in {b'COLL',b'COL2',b'COL3',b'COL4'} or l<64 or i+8+l>len(d):break
   nm=nm.split(b'\0')[0].decode('ascii','replace').lower()
   if mid>0 and nm+'.dff' in entries:colids[mid].add(nm)
   i+=8+l
 verified={mid:next(iter(nms)) for mid,nms in colids.items() if len(nms)==1}
 verified_rows=[];newdefs={};backup_only=set()
 for src,idx,row in rows:
  mid=row[7];old=defs.get(mid)
  if '_stream' in src:
   if mid not in verified:
    # Many vegetation/LOD models intentionally have no associated COL. The
    # original IDE supplies a real name, but this lacks an independent match.
    # Never use this fallback for an explicitly ambiguous collision ID.
    if not args.include_backup_only or mid in colids or not old or old[0]+'.dff' not in entries:continue
    d=old;backup_only.add((src,idx))
   else:
    model=verified[mid]
    if old and old[0]==model:d=old
    else:d=by_name.get(model,(model,model,200.0))
  else:
   if not old or (mid in verified and old[0]!=verified[mid]):continue
   d=old
  if mid in newdefs and newdefs[mid][0]!=d[0]:continue
  newdefs[mid]=d
  verified_rows.append((src,idx,row))
 defs=newdefs;rows=verified_rows
 print('original placement candidates',len(rows),'backup-only streaming IDs',len(backup_only))
 candidates={}
 checked=set()
 def walk(b,names,depth=0):
  if depth>10:return
  i=0
  while i+12<=len(b):
   typ,l,v=struct.unpack_from('<III',b,i)
   if i+12+l>len(b):break
   x=b[i+12:i+12+l]
   if typ in [0x10,0x1a,0xf,8,7,6]:walk(x,names,depth+1)
   elif typ==2:
    raw=x.split(b'\0')[0]
    if raw and all(32<=c<127 for c in raw):names.add(raw.decode().lower())
   i+=12+l
 for name,idx,row in rows:
  mid=row[7]
  if mid in checked:continue
  checked.add(mid)
  if mid not in defs:continue
  model,_,_=defs[mid]
  if model+'.dff' not in entries:continue
  d=get(model+'.dff')
  if d[:4]!=b'\x10\0\0\0' or len(d)<28 or not 0<struct.unpack_from('<I',d,24)[0]<=256:continue
  ns=set();walk(d,ns)
  if ns<=tex.keys():candidates[mid]=(model,ns)
 matches=[(n,i,r,candidates[r[7]]) for n,i,r in rows if r[7] in candidates]
 print('texture-compatible matches',len(candidates),'placements',len(matches))

sys.path.insert(0,str(args.dragonff_dir.resolve()))
from gtaLib.dff import dff, Atomic
wanted={m for _,_,_,(m,_) in matches}
picked=[(n,i,row,model,ns) for n,i,row,(model,ns) in matches if model in wanted]
if not picked: raise RuntimeError("no verified, raw-texture-compatible placements")
out.mkdir(parents=True,exist_ok=True)
def chunk(t,p):return struct.pack('<III',t,len(p),0x1803ffff)+p
files={}; actual=[]; failures={}; attempted=set(); repaired=set()
def conversion_timeout(signum, frame):
 raise TimeoutError("model decoder exceeded time limit")
if hasattr(signal,'SIGALRM'):signal.signal(signal.SIGALRM,conversion_timeout)
with ExitStack() as stack:
 f=stack.enter_context(q.open('rb'))
 textures={source:stack.enter_context(source.open('rb')) for source in set(texture_source.values())}
 for source,idx,row,model,ns in picked:
  if model in attempted: continue
  attempted.add(model)
  if len(attempted)%500==0:print('converted scan',len(attempted),'of',len(wanted),flush=True)
  try:
    if hasattr(signal,'alarm'):signal.alarm(3)
    o,s,a=entries[model+'.dff'];f.seek(o*2048);raw=f.read((a or s)*2048);_,l,_=struct.unpack_from('<III',raw)
    declared=struct.unpack_from('<I',raw,24)[0]
    obj=dff()
    try:obj.load_memory(raw[:l+12])
    except Exception:obj=dff()
    # Some original mobile world containers have expanded geometry but stale
    # outer lengths. Prefer the verified complete original atomic table.
    if len(obj.clumps)!=1 or len(obj.clumps[0].atomic_list)!=declared:
     try:
      replacement=dff();replacement.load_memory(repair_world_container(raw))
      if len(replacement.clumps)!=1 or len(replacement.clumps[0].atomic_list)!=declared:
       raise ValueError("incomplete repaired world atomics")
      obj=replacement;repaired.add(model)
     except Exception:pass
    if len(obj.clumps)!=1:raise ValueError("unsupported clump count")
    c=obj.clumps[0]
    if not c.geometry_list or not c.frame_list:raise ValueError("missing geometry or frames")
    # Some converted mobile files omit the atomic after the native geometry.
    # A single root mesh with explicitly named Omni light helpers has an
    # unambiguous static binding. Never infer multi-mesh atomic links.
    if not c.atomic_list and declared==1 and len(c.geometry_list)==1:
     roots=[i for i,fr in enumerate(c.frame_list) if fr.parent==-1]
     if len(roots)!=1:raise ValueError("ambiguous root frame")
     rootidx=roots[0];root=c.frame_list[rootidx]
     if len(c.frame_list)>1:
      if root.name.lower() not in (model,model+'_l0') or not all(
          i==rootidx or (fr.parent==rootidx and fr.name.lower().startswith('omni'))
          for i,fr in enumerate(c.frame_list)):
       raise ValueError("unresolved atomic binding")
     a=Atomic();a.flags=5;a.frame=rootidx;c.atomic_list.append(a)
    if len(c.atomic_list)!=declared or any(not 0<=a.frame<len(c.frame_list) or not 0<=a.geometry<len(c.geometry_list) for a in c.atomic_list):
     raise ValueError("incomplete atomic references")
    ns=set()
    for g in c.geometry_list:
     ns.update(x.name.lower() for material in g.materials for x in material.textures if x.name)
     if not g.triangles:g.triangles=list(g.extensions.get('mat_split',[]))
     if not g.vertices or not g.triangles or not all(0<=i<len(g.vertices) for tri in g.triangles for i in (tri.a,tri.b,tri.c)):
      raise ValueError("invalid mesh triangle data")
     if not all(math.isfinite(v) for point in g.vertices for v in point):
      raise ValueError("nonfinite vertex")
     g.export_flags['exclude_geo_faces']=False;g.export_flags['export_normals']=bool(g.normals)
     for k in ('mat_split','breakable_model'):g.extensions.pop(k,None)
    if not ns<=tex.keys():raise ValueError("missing original material textures")
    files[model+'.dff']=obj.write_memory(0x36003)
    records=[]
    for name in sorted(ns):
     record=tex[name];w,hi=record.width,record.height
     pixels=read_base_pixels(textures[texture_source[name]],record)
     fmt=0x31545844 if record.block_bytes==8 else 0x35545844
     rec=struct.pack('<II32s32sIIHHBBBBI',9,0,name.encode(),b'',0,fmt,w,hi,16,1,4,8,len(pixels))+pixels
     records.append(chunk(0x15,chunk(1,rec)+chunk(3,b'')))
    files[model+'.txd']=chunk(0x16,chunk(1,struct.pack('<HH',len(records),0))+b''.join(records)+chunk(3,b''))
  except Exception as e:
   failures[model]=str(e);files.pop(model+'.dff',None);files.pop(model+'.txd',None)
  finally:
   if hasattr(signal,'alarm'):signal.alarm(0)
 actual=[(source,idx,row,model) for source,idx,row,model,ns in picked if model+'.dff' in files and model+'.txd' in files]
 col=bytearray()
 for name,(o,s,a) in entries.items():
  if not name.endswith('.col'):continue
  f.seek(o*2048);raw=f.read((a or s)*2048);i=0
  while i+72<=len(raw):
   tag,l,nm,mid=struct.unpack_from('<4sI22sH',raw,i)
   if tag not in {b'COLL',b'COL2',b'COL3',b'COL4'} or l<64 or i+8+l>len(raw):break
   nm=nm.split(b'\0')[0].decode('ascii','replace').lower()
   if nm in wanted and nm+'.dff' in files:col.extend(raw[i:i+8+l])
   i+=8+l
assert col
(out/'section.col').write_bytes(col)
# Model ID and name from exact collision headers; draw distance is temporary test metadata; use original IPL transforms.
(out/'section.ide').write_text('objs\n'+''.join(f'{mid}, {m}, {m}, 1, {defs[mid][2]}, 0\n' for mid,m in sorted({(r[7],m) for _,_,r,m in actual}))+'end\n')
# Preserve original IPL parent LOD references where both placements were imported.
placement_idx={(src,idx):i for i,(src,idx,r,m) in enumerate(actual)}
def lod_for(src,r):
 if r[9]<0:return -1
 parent=src.split('_stream',1)[0]+'.ipl' if '_stream' in src else src
 return placement_idx.get((parent,r[9]),-1)
(out/'section.ipl').write_text('inst\n'+''.join(f'{r[7]}, {m}, {r[8]&255}, '+', '.join(str(x) for x in r[:7])+f', {lod_for(src,r)}\n' for src,idx,r,m in actual)+'end\n')
print('retained LOD relations',sum(lod_for(src,r)>=0 for src,idx,r,m in actual))
sector=2048;offset=math.ceil((8+32*len(files))/sector);directory=bytearray(b'VER2'+struct.pack('<I',len(files)))
for name,d in files.items():
 size=math.ceil(len(d)/sector)
 directory.extend(struct.pack('<IHH24s',offset,size,0,name.encode()))
 offset+=size
directory.extend(b'\0'*((-len(directory))%sector))
with (out/'section.img').open('wb') as output:
 output.write(directory)
 for data in files.values():
  output.write(data);output.write(b'\0'*((-len(data))%sector))
environment_files=[]
if args.include_environment:
 for name in ("timecyc.dat","water.dat","handling.cfg","carcols.dat"):
  source=backup/name
  # A partial weather/water pair would make GameplayFiles reject the import.
  if name in ("timecyc.dat","water.dat") and not all((backup/n).is_file() for n in ("timecyc.dat","water.dat")):continue
  if source.is_file() and source.resolve().is_relative_to(backup) and 0<source.stat().st_size<=16*1024*1024:
   (out/name).write_bytes(source.read_bytes());environment_files.append(name)
 if ("timecyc.dat" in environment_files)!=("water.dat" in environment_files):
  for name in ("timecyc.dat","water.dat"):
   (out/name).unlink(missing_ok=True)
   if name in environment_files:environment_files.remove(name)
summary={'environment_files':environment_files,'models':len(files)//2,'placements':len(actual),'failures':failures,'repaired_original_containers':len(repaired-set(failures)),'source':'local user-supplied files','partial':True,'region':args.region,'area_selection':'interiors-only' if args.interiors_only else 'all-areas' if args.include_interiors else 'outdoor','backup_only_streaming_placements':sum((src,idx) in backup_only for src,idx,r,m in actual),'texture_stats':dict(texture_stats),'shared_only_texture_names':shared_added}
(out/'import_report.json').write_text(json.dumps(summary,indent=2)+'\n')
print('Converted',summary['models'],'unique models,',summary['placements'],'placements; failures:',len(failures))
