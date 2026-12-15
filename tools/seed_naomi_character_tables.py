#!/usr/bin/env python3
"""Seed the original dispatch tables containing observed character task targets."""
import hashlib,json,struct
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
p=ROOT/'cache/naomi/upper/game_0_8c021000.bin';data=p.read_bytes();assert hashlib.sha256(data).hexdigest()=='75d81d6d3cbc4e904ff6d6c46b1b68a6abe70d709360f8020b41835cfc7bdb11';base=0x8c021000
ranges=[(0x8c1170c0,0x8c117168,[0x8c03469c,0x8c03482c]),(0x8c11f15c,0x8c11f794,[0x8c0403c0,0x8c040b98])];records=[];targets=set()
for lo,hi,observed in ranges:
 raw=data[lo-base:hi-base];words=struct.unpack('<'+'I'*(len(raw)//4),raw);assert all(v==0 or(v%2==0 and base<=v<0x8c110000)for v in words);assert set(observed)<=set(words)
 targets.update(set(words)-{0});records.append(dict(start=f'{lo:08x}',end=f'{hi:08x}',bytes=len(raw),sha256=hashlib.sha256(raw).hexdigest(),observed_targets=[f'{v:08x}'for v in observed],targets=[f'{v:08x}'for v in words if v]))
seed=ROOT/'cache/naomi/upper/extra_entries.txt';prior={int(s.split('#')[0].strip(),0)for s in seed.read_text().splitlines()if s.split('#')[0].strip()};seed.write_text('\n'.join(hex(v)for v in sorted(prior|targets))+'\n')
r=dict(passed=True,source_image_sha256=hashlib.sha256(data).hexdigest(),basis='Contiguous original static dispatch tables containing independently observed indirect task calls. No whole-image pointer/code sweep.',tables=records,new_seeds=len(targets-prior),runtime_interpretation=False)
(ROOT/'reference/naomi_character_dispatch_tables.json').write_text(json.dumps(r,indent=2)+'\n');print(json.dumps(dict(new_seeds=r['new_seeds'],tables=len(records))))
