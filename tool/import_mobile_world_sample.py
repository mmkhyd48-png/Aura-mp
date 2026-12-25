"""Offline, partial Los Santos test import from user-supplied mobile game data.

Requires a separately installed DragonFF checkout (GPLv3); no game data or
DragonFF code is bundled. Supports only raw BC1/BC3 records and single-frame
single-mesh DFF conversions. Never upload the generated asset files.
"""
from pathlib import Path
import argparse,struct,collections,re,math,json,sys

parser=argparse.ArgumentParser(description=__doc__)
parser.add_argument("--models-img", type=Path, required=True)
parser.add_argument("--textures-bin", type=Path, required=True)
parser.add_argument("--data-dir", type=Path, required=True, help="extracted original GTA SA data folder")
parser.add_argument("--dragonff-dir", type=Path, required=True, help="separate DragonFF source checkout")
parser.add_argument("--output", type=Path, required=True, help="new empty output directory")
args=parser.parse_args()
q,t,backup,out=(p.resolve() for p in (args.models_img,args.textures_bin,args.data_dir,args.output))
if out.exists() and (not out.is_dir() or any(out.iterdir())):
    parser.error("output must be a new or empty directory")
if not q.is_file() or not t.is_file() or not (backup/"maps"/"LA").is_dir() or not (args.dragonff_dir/"gtaLib"/"dff.py").is_file():
    parser.error("missing source IMG, texture archive, original data folder or DragonFF checkout")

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
tex={};raw_count=0
with t.open('rb') as f:
 h=struct.unpack('<16I',f.read(64));assert h[0]==826495826 and h[3]==t.stat().st_size
 f.seek(h[6]);meta=f.read(h[7]).decode().splitlines();f.seek(h[9]);offs=struct.unpack('<'+str(h[10]//4)+'I',f.read(h[10]))
 for i,line in enumerate(meta[1:]):
  m=re.match(r'"([^"]+)" width=(\d+) height=(\d+)',line)
  if not m or offs[i+1]==0xffffffff:continue
  p=h[12]+offs[i+1]
  if not h[12]<=p<=h[12]+h[13]-16:continue
  f.seek(p);key,w,h2,l,flag=struct.unpack('<IHHII',f.read(16));h2&=0x7fff
  if not (w and h2 and w<=4096 and h2<=4096) or p+12+l>h[12]+h[13]:continue
  if (w,h2)!=(int(m[2]),int(m[3])):continue
  calc=lambda bs:sum(max(1,(max(1,w>>k)+3)//4)*max(1,(max(1,h2>>k)+3)//4)*bs for k in range(max(w,h2).bit_length()))
  if flag==0 and l-4 in [calc(8),calc(16)]:
   tex[m[1].lower()]=(w,h2,l,p+16,8 if l-4==calc(8) else 16);raw_count+=1
print('raw texture records',raw_count,'names',len(tex),'original static ID definitions',len(defs))
rows=[]
for p in sorted((backup/'maps'/'LA').glob('*')):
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
   if defs.get(mid,('',))[0]==a[1].lower() and r[8]&255==0:rows.append((p.name.lower(),idx,r))
  except (ValueError,IndexError):pass
  idx+=1
with q.open('rb') as f:
 hh=f.read(8);assert hh[:4]==b'VER2';n=struct.unpack('<I',hh[4:])[0]
 entries={e[3].split(b'\0')[0].decode('ascii','replace').lower():e[:3] for e in [struct.unpack('<IHH24s',f.read(32)) for _ in range(n)]}
 def get(n):
  o,s,a=entries[n];f.seek(o*2048);return f.read((a or s)*2048)
 for name in entries:
  if name.startswith(('lae','law','las','lan','lawn','lahills')) and name.endswith('.ipl'):
   d=get(name)
   if d[:4]!=b'bnry':continue
   n=struct.unpack_from('<I',d,4)[0];off=struct.unpack_from('<I',d,28)[0]
   for i in range(n):
    if off+(i+1)*40>len(d):break
    row=struct.unpack_from('<7fiIi',d,off+i*40)
    if row[8]&255==0:rows.append((name,i,row))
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
 verified_rows=[];newdefs={}
 for src,idx,row in rows:
  mid=row[7];old=defs.get(mid)
  if '_stream' in src:
   if mid not in verified:continue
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
 print('original outdoor LA placements with verified names',len(rows))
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
  if d[:4]!=b'\x10\0\0\0' or len(d)<28 or struct.unpack_from('<I',d,24)[0]!=1:continue
  ns=set();walk(d,ns)
  if ns and ns<=tex.keys():candidates[mid]=(model,ns)
 matches=[(n,i,r,candidates[r[7]]) for n,i,r in rows if r[7] in candidates]
 print('raw texture matches',len(candidates),'placements',len(matches))

sys.path.insert(0,str(args.dragonff_dir.resolve()))
from gtaLib.dff import dff, Atomic
wanted={m for _,_,_,(m,_) in matches}
picked=[(n,i,row,model,ns) for n,i,row,(model,ns) in matches if model in wanted]
if not picked: raise RuntimeError("no verified, raw-texture-compatible placements")
out.mkdir(parents=True,exist_ok=True)
def chunk(t,p):return struct.pack('<III',t,len(p),0x1803ffff)+p
files={}; actual=[]; failures={}; attempted=set()
with q.open('rb') as f,t.open('rb') as textures:
 for source,idx,row,model,ns in picked:
  if model in attempted: continue
  attempted.add(model)
  try:
    o,s,a=entries[model+'.dff'];f.seek(o*2048);raw=f.read((a or s)*2048);_,l,_=struct.unpack_from('<III',raw)
    obj=dff();obj.load_memory(raw[:l+12]);assert len(obj.clumps)==1
    c=obj.clumps[0];assert len(c.geometry_list)==1 and len(c.frame_list)==1
    g=c.geometry_list[0]
    ns={x.name.lower() for material in g.materials for x in material.textures if x.name}
    assert ns and ns<=tex.keys()
    if not g.triangles:g.triangles=list(g.extensions['mat_split'])
    assert g.triangles and all(0<=i<len(g.vertices) for t in g.triangles for i in (t.a,t.b,t.c))
    g.export_flags['exclude_geo_faces']=False;g.export_flags['export_normals']=bool(g.normals)
    for k in ('mat_split','breakable_model'):g.extensions.pop(k,None)
    if not c.atomic_list and struct.unpack_from('<I',raw,24)[0]==1:
     a=Atomic();a.flags=5;c.atomic_list.append(a)
    assert len(c.atomic_list)==1
    files[model+'.dff']=obj.write_memory(0x36003)
    records=[]
    for name in sorted(ns):
     w,hi,l,pos,block=tex[name];base=((w+3)//4)*((hi+3)//4)*block
     textures.seek(pos);pixels=textures.read(base)
     fmt=0x31545844 if block==8 else 0x35545844
     rec=struct.pack('<II32s32sIIHHBBBBI',9,0,name.encode(),b'',0,fmt,w,hi,16,1,4,8,len(pixels))+pixels
     records.append(chunk(0x15,chunk(1,rec)+chunk(3,b'')))
    files[model+'.txd']=chunk(0x16,chunk(1,struct.pack('<HH',len(records),0))+b''.join(records)+chunk(3,b''))
  except Exception as e:
   failures[model]=str(e);files.pop(model+'.dff',None);files.pop(model+'.txd',None)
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
sector=2048;offset=math.ceil((8+32*len(files))/sector);directory=bytearray(b'VER2'+struct.pack('<I',len(files)));payload=bytearray()
for name,d in files.items():
 size=math.ceil(len(d)/sector)
 directory.extend(struct.pack('<IHH24s',offset,size,0,name.encode()))
 payload.extend(d+b'\0'*(size*sector-len(d)));offset+=size
directory.extend(b'\0'*((-len(directory))%sector))
(out/'section.img').write_bytes(directory+payload)
summary={'models':len(files)//2,'placements':len(actual),'failures':failures,'source':'local user-supplied files','partial':True}
(out/'import_report.json').write_text(json.dumps(summary,indent=2)+'\n')
print('Converted',summary['models'],'unique models,',summary['placements'],'placements; failures:',len(failures))
