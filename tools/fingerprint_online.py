#!/usr/bin/env python3
"""Bind lobbies to the actual native CPU, state, rule and network sources."""
import argparse
from pathlib import Path
import hashlib
import json
ROOT=Path(__file__).resolve().parents[1]

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--mix-aot-receipt',type=Path)
    args=parser.parse_args()
    sources={ROOT/'tools/prepare_gemfighter_widescreen.py',
             ROOT/'tools/prepare_hyper_max_stage_data.py',ROOT/'tools/prepare_hyper_max_results.py',
             ROOT/'tools/prepare_hyper_max_music.py'}
    for directory in ['src','third_party/cps2recomp','third_party/RecompHostKit/src','third_party/RecompHostKit/include']:
        sources.update(p for p in (ROOT/directory).rglob('*') if p.suffix in {'.h','.hpp','.cpp','.c'} and p.name!='online_build_id.h')
    for directory in (ROOT/'cache/aot').iterdir():
        if directory.name in {'max','naomi','saturn'} or directory.name.endswith('_linked'):continue
        sources.update(p for p in directory.rglob('*') if p.suffix in {'.cpp','.c','.h'})
    sources.update((ROOT/'PrivateRestore/CurrentNative/upper_finisher_sound').glob('z80_*'))
    sources.add(ROOT/'tools/generate_max_native_layout.py')
    digest=hashlib.sha256();records=[]
    for p in sorted(sources):
        name=p.relative_to(ROOT).as_posix();data=p.read_bytes();sha=hashlib.sha256(data).digest()
        digest.update(name.encode()+b'\0'+sha);records.append({'path':name,'sha256':sha.hex()})
    if args.mix_aot_receipt:
        name='sfz3mix-aot/mix-aot.json'
        sha=hashlib.sha256(args.mix_aot_receipt.read_bytes()).digest()
        digest.update(name.encode()+b'\0'+sha);records.append({'path':name,'sha256':sha.hex()})
    raw=digest.digest();target=ROOT/'src/online_build_id.h'
    text='#pragma once\n#include <array>\n#include <cstdint>\nnamespace alpha { inline constexpr std::array<std::uint8_t,32> onlineBuildId={'+','.join('0x%02x'%b for b in raw)+'}; }\n'
    if not target.exists() or target.read_text()!=text:target.write_text(text)
    evidence = ROOT/'evidence'
    evidence.mkdir(exist_ok=True)
    (evidence/'online_build_identity.json').write_text(json.dumps({'sha256':raw.hex(),'files':records},indent=2)+'\n')
    print('Online native build fingerprint: '+raw.hex())

if __name__=='__main__':main()
