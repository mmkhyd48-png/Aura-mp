"""Recover selected original mobile HUD/control textures into a private data folder.

Only reads the user's unencrypted RSC1 texture cache. No texture is bundled
with the launcher or distributed with source. Missing textures are omitted.
"""
import argparse
import io
import struct
from pathlib import Path
from PIL import Image
from mobile_texture_records import load_texture_index, read_base_pixels

NAMES = ('fist','lockon','left','right','up','down','arrow_hud','radar_north')

def decode_dds(width,height,block_bytes,data):
    fourcc=b'DXT1' if block_bytes==8 else b'DXT5'
    header=(struct.pack('<7I',124,0x81007,height,width,len(data),0,1)+
            b'\0'*44+struct.pack('<II4s5I',32,4,fourcc,0,0,0,0,0)+
            struct.pack('<5I',0x1000,0,0,0,0))
    return Image.open(io.BytesIO(b'DDS '+header+data)).convert('RGBA')

def extract(texture,output):
    directory=output/'controls'
    if directory.exists() and any(directory.iterdir()):
        raise ValueError('Output controls directory must be empty')
    directory.mkdir(parents=True,exist_ok=True)
    records,_=load_texture_index(texture)
    with texture.open('rb') as stream:
        for name in NAMES:
            record=records.get(name)
            if not record or max(record.width,record.height)>512:
                print(name,'unavailable');continue
            image=decode_dds(record.width,record.height,record.block_bytes,read_base_pixels(stream,record))
            image.save(directory/(name+'.png'))
            print(name,image.size)

if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--texture-bin',type=Path,required=True)
    parser.add_argument('--output',type=Path,required=True)
    args=parser.parse_args()
    extract(args.texture_bin,args.output)
