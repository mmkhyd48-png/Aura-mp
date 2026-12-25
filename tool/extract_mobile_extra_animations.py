"""Extract optional original animation banks from a private user-owned IMG.

The car bank's relaxed sitting clip is an alternative seated pose, not an
exact stock steering or enter/exit animation. No game assets are bundled.
"""
import argparse
from pathlib import Path
from extract_mobile_animation import bank_from_img

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--models-img',type=Path,required=True)
    p.add_argument('--output-dir',type=Path,required=True)
    a=p.parse_args()
    a.output_dir.mkdir(parents=True,exist_ok=True)
    specs=[
      ('car.ifp','sit_relaxed','vehicle.ifp','.actions','seated=sit_relaxed\n'),
      ('swim.ifp','swim_breast','swimming.ifp','.clip','swim_breast\n'),
    ]
    for source,clip,name,sidecar,mapping in specs:
        data,names=bank_from_img(a.models_img,source)
        if clip not in names:raise ValueError('Original clip not available: '+clip)
        bank=a.output_dir/name;meta=Path(str(bank)+sidecar)
        if bank.exists() or meta.exists():raise ValueError('Choose a new optional bank output')
        bank.write_bytes(data);meta.write_text(mapping)
    print('Extracted original seated and swimming alternatives; keep private.')
if __name__=='__main__':main()
