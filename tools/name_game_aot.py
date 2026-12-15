#!/usr/bin/env python3
"""Prepare source-verified linked native functions with unique symbols."""
import argparse
import hashlib
import json
from pathlib import Path
import re

from alpha2_title_positions189 import title_constants, restore_title_constants
from gold_speed import restore_alpha2_speed

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--source',type=Path,required=True)
    p.add_argument('--output',type=Path,required=True)
    p.add_argument('--name',required=True)
    a=p.parse_args()
    if not re.fullmatch('[a-z][a-z0-9_]*',a.name):raise ValueError('Invalid symbol prefix')
    if a.source.resolve()==a.output.resolve():raise ValueError('Keep original AOT cache unchanged')
    a.output.mkdir(parents=True,exist_ok=True)
    manifests=[]
    positions=title_constants(a.name,a.source.name)
    found=set()
    for f in sorted(a.source.iterdir()):
        if f.suffix not in ['.cpp','.h']:continue
        original=f.read_text()
        text=restore_title_constants(original,positions,found)
        text=restore_alpha2_speed(a.name,a.source.name,f.name,text)
        renamed=re.sub(r'\b(z?fn_[0-9A-F]+)\b',lambda m:a.name+'_'+m[1],text)
        for kind in ['Native','Z80']:
            renamed=renamed.replace(f'const {kind}Code k{kind}Code =',f'extern const {kind}Code k_{a.name}_{kind}Code =')
        # Renaming is deliberately invertible: no guest statements, constants,
        # instruction order or control flow may change.
        restored=re.sub(r'\b'+re.escape(a.name)+r'_(z?fn_[0-9A-F]+)\b',r'\1',renamed)
        for kind in ['Native','Z80']:
            restored=restored.replace(f'extern const {kind}Code k_{a.name}_{kind}Code =',f'const {kind}Code k{kind}Code =')
        if restored!=text:raise ValueError('Non-invertible generated-code change')
        destination=a.output/f.name
        if not destination.exists() or destination.read_text()!=renamed:destination.write_text(renamed)
        manifests.append(dict(file=f.name,source_sha256=hashlib.sha256(original.encode()).hexdigest(),linked_sha256=hashlib.sha256(renamed.encode()).hexdigest()))
    if found!=positions.keys():
        raise ValueError(f'Missing {a.name} opening logo instructions: {positions.keys()-found}')
    current_files = {record['file'] for record in manifests}
    for path in a.output.iterdir():
        if re.fullmatch(r'(?:native|z80)_(?:\d+\.cpp|table\.cpp|decl\.h)',path.name) and path.name not in current_files:
            path.unlink()
    (a.output/'symbol_manifest.json').write_text(json.dumps(manifests,indent=2)+'\n')
    print(f'{a.name}: {len(manifests)} generated files named, {len(found)} source-verified title constants restored')

if __name__=='__main__':main()
