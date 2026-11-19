#!/usr/bin/env python3
"""Verify instrument files survive embedding in both app and AU resources."""
from pathlib import Path
import hashlib,sys
r=Path(__file__).resolve().parents[1]
expected={p.name:hashlib.sha256(p.read_bytes()).digest() for p in (r/'Firmware/Modules').glob('*.epwasm')}
for arg in sys.argv[1:]:
 app=Path(arg)
 for bundle in [app,*app.rglob('*.appex')]:
  folder=bundle/('Contents/Resources' if (bundle/'Contents').exists() else '')/'Modules'
  assert folder.is_dir(),f'Missing instrument resources: {folder}'
  for name,digest in expected.items():
   p=folder/name
   assert p.is_file() and hashlib.sha256(p.read_bytes()).digest()==digest,f'Missing/stale instrument: {p}'
  print(f'{bundle.name}: all {len(expected)} instrument modules retained')
