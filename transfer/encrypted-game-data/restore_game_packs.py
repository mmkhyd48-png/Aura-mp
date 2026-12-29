#!/usr/bin/env python3
"""Restore locally authorized Aura MP game packs from an authenticated encrypted backup.
Install cryptography if missing: python3 -m pip install cryptography
Usage: python3 restore_game_packs.py /path/to/AuraMP-Game-Backup-Recovery-Key.txt
The recovery key is private and must not be committed or posted publicly.
"""
from pathlib import Path
import hashlib, json, sys, os
from cryptography.hazmat.primitives.ciphers.aead import AESGCM
if len(sys.argv)!=2:
    raise SystemExit("Usage: python3 restore_game_packs.py RECOVERY_KEY_FILE")
base=Path(__file__).resolve().parent
key=hashlib.sha256(Path(sys.argv[1]).read_bytes().strip()).digest()
cipher=AESGCM(key)
manifest=json.loads((base/'manifest.json').read_text())
out=base.parent.parent/'restored-private-game-data'
out.mkdir(exist_ok=True)
for item in manifest['files']:
    p=out/(item['name']+'.partial')
    h=hashlib.sha256()
    try:
        with p.open('wb') as f:
            for part in item['parts']:
                blob=(base/'parts'/part['name']).read_bytes()
                if len(blob)!=part['size'] or hashlib.sha256(blob).hexdigest()!=part['sha256']:
                    raise ValueError('Damaged part '+part['name'])
                aad=f"AuraMP encrypted backup v1:{item['name']}:{part['index']}".encode()
                data=cipher.decrypt(blob[:12],blob[12:],aad)
                h.update(data);f.write(data)
        if p.stat().st_size!=item['size'] or h.hexdigest()!=item['sha256']:
            raise ValueError('Restored file checksum mismatch')
        os.replace(p,out/item['name'])
        print('OK:',item['name'],h.hexdigest())
    except Exception:
        p.unlink(missing_ok=True)
        raise
