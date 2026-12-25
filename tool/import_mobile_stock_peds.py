"""Prepare original stock pedestrian skins for a private Aura MP installation.

Uses the separate actor converter and user-supplied files only. Numeric output
names match the original peds.ide IDs; no assets should be bundled or published.
The original locomotion.ifp and sidecar are supplied separately.
"""
import argparse
import concurrent.futures
import json
import re
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

def definitions(path):
    found={}
    ambiguous=set()
    section=''
    for raw in path.read_text(encoding='latin1').splitlines():
        line=raw.split('#',1)[0].strip()
        if not line: continue
        if ',' not in line:
            section=line.lower()
            continue
        if section!='peds': continue
        fields=[v.strip() for v in line.split(',')]
        try: ident=int(fields[0]); name=fields[1].lower()
        except (ValueError,IndexError): continue
        if not 0<=ident<=311 or not re.fullmatch(r'[a-z0-9_()\-]{1,20}',name): continue
        if ident in found and found[ident]!=name: ambiguous.add(ident)
        found[ident]=name
    return {i:n for i,n in found.items() if i not in ambiguous and i!=7}

def main():
    p=argparse.ArgumentParser(description=__doc__)
    for name in ('models-img','textures-bin','dragonff-dir','peds-ide','output'):
        p.add_argument('--'+name,type=Path,required=True)
    p.add_argument('--shared-textures-bin',type=Path,action='append',default=[])
    p.add_argument('--ids',type=int,nargs='+',help='optional exact test subset')
    p.add_argument('--workers',type=int,default=2,choices=(1,2,3,4))
    args=p.parse_args()
    models=definitions(args.peds_ide)
    if args.ids:
        missing=set(args.ids)-models.keys()
        if missing: p.error('unknown/ambiguous/default stock IDs: '+str(sorted(missing)))
        models={i:models[i] for i in sorted(set(args.ids))}
    if args.output.exists() and any(args.output.iterdir()): p.error('output must be new or empty')
    args.output.mkdir(parents=True,exist_ok=True)
    converter=Path(__file__).with_name('import_mobile_actor.py')
    def convert(item):
        ident,name=item
        with tempfile.TemporaryDirectory(prefix='stock-ped-',dir=args.output) as temp:
            target=Path(temp)
            cmd=[sys.executable,str(converter),'--models-img',str(args.models_img),'--textures-bin',str(args.textures_bin),
                '--dragonff-dir',str(args.dragonff_dir),'--model',name,'--preserve-skin','--output',str(target)]
            for path in args.shared_textures_bin: cmd+=['--shared-textures-bin',str(path)]
            try:
                subprocess.run(cmd,check=True,capture_output=True,text=True,timeout=90)
                for ext in ('dff','txd'):
                    source=target/(name+'.'+ext)
                    if not source.is_file() or source.stat().st_size>4*1024*1024: raise ValueError('asset missing or over cap')
                for ext in ('dff','txd'): shutil.move(target/(name+'.'+ext),args.output/(str(ident)+'.'+ext))
                return ident,name,None
            except (subprocess.SubprocessError,ValueError,OSError) as exc:
                return ident,name,str(getattr(exc,'stderr',None) or exc).splitlines()[-1][:240]
    result={'converted':{},'failed':{}}
    with concurrent.futures.ThreadPoolExecutor(max_workers=args.workers) as pool:
        for ident,name,error in pool.map(convert,sorted(models.items())):
            if error is None: result['converted'][str(ident)]=name
            else: result['failed'][str(ident)]={'name':name,'reason':error}
            if (len(result['converted'])+len(result['failed']))%20==0:
                print('Processed',len(result['converted'])+len(result['failed']),'of',len(models),flush=True)
    (args.output/'manifest.json').write_text(json.dumps(result,indent=2)+'\n')
    print('Converted',len(result['converted']),'original stock skins;',len(result['failed']),'unavailable',flush=True)
    return 0 if result['converted'] else 1

if __name__=='__main__': raise SystemExit(main())
