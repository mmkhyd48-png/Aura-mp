#!/usr/bin/env python3
"""Reassemble split project backups and verify byte integrity."""
from pathlib import Path
import hashlib,json
base=Path(__file__).resolve().parent
manifest=json.loads((base/'manifest.json').read_text())
out=base/'restored'
out.mkdir(exist_ok=True)
for item in manifest['files']:
    dest=out/item['name']
    h=hashlib.sha256()
    with dest.open('wb') as f:
        for part in item['parts']:
            data=(base/'parts'/part['file']).read_bytes()
            if len(data)!=part['size'] or hashlib.sha256(data).hexdigest()!=part['sha256']:
                raise RuntimeError('Corrupt or missing part: '+part['file'])
            h.update(data);f.write(data)
    if h.hexdigest()!=item['sha256']:
        dest.unlink(missing_ok=True)
        raise RuntimeError('Incorrect SHA256: '+item['name'])
    print('OK',dest.name, item['sha256'])
