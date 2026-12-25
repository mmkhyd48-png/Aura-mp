"""Extract the 64 original path-node regions and population files from owner-provided GTA assets."""
import argparse
import re
import struct
import zipfile
from pathlib import Path

def extract(models_img: Path, data_zip: Path, output: Path) -> None:
    if output.exists() and any(output.iterdir()):
        raise ValueError('Output directory must be empty')
    output.mkdir(parents=True, exist_ok=True)
    nodes_dir = output / 'paths'
    nodes_dir.mkdir()
    size = models_img.stat().st_size
    nodes = set()
    totals = [0, 0, 0]
    with models_img.open('rb') as stream:
        header = stream.read(8)
        if len(header) != 8 or header[:4] != b'VER2':
            raise ValueError('Expected original IMG v2')
        count = struct.unpack_from('<I', header, 4)[0]
        if count > 100000 or 8 + count * 32 > size:
            raise ValueError('Invalid IMG directory')
        entries = [struct.unpack('<IHH24s', stream.read(32)) for _ in range(count)]
        for offset, sectors, archive_sectors, raw_name in entries:
            name = raw_name.split(b'\0', 1)[0].decode('ascii', errors='ignore').lower()
            match = re.fullmatch(r'nodes([0-9]{1,2})\.dat', name)
            if not match:
                continue
            region = int(match.group(1))
            if region >= 64 or region in nodes:
                raise ValueError('Duplicate or invalid path region')
            length = sectors * 2048
            start = offset * 2048
            if length <= 0 or length > 4*1024*1024 or start < 8+count*32 or start+length > size:
                raise ValueError('Invalid path region extent')
            stream.seek(start)
            data = stream.read(length)
            n, cars, peds, carlinks, links = struct.unpack_from('<5i', data)
            if not (0 <= n <= 100000 and 0 <= cars <= n and n == cars+peds
                    and 0 <= carlinks <= 100000 and 0 <= links <= 200000):
                raise ValueError('Invalid path region counts')
            # Exact original PC/mobile PathData layout, excluding IMG padding.
            total = 20+n*28+carlinks*14+(links+192)*4+links*2+(links+192)*2
            if total > len(data) or len(data)-total >= 2048:
                raise ValueError('Unexpected path region size')
            (nodes_dir / name).write_bytes(data[:total])
            nodes.add(region)
            totals = [totals[0]+n, totals[1]+cars, totals[2]+peds]
    if nodes != set(range(64)):
        raise ValueError('Incomplete original path-node archive')
    with zipfile.ZipFile(data_zip) as backup:
        for name in ('popcycle.dat', 'cargrp.dat', 'pedgrp.dat'):
            info = backup.getinfo('data/' + name)
            if not 0 < info.file_size <= 1024*1024:
                raise ValueError('Invalid population data size')
            (output / name).write_bytes(backup.read(info))
    print(f'Extracted 64 regions, {totals[0]} total nodes, {totals[1]} road and {totals[2]} pedestrian nodes')

if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--models-img', type=Path, required=True)
    parser.add_argument('--data-zip', type=Path, required=True)
    parser.add_argument('--output', type=Path, required=True)
    args = parser.parse_args()
    extract(args.models_img, args.data_zip, args.output)
