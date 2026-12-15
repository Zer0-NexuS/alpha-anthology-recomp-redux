#!/usr/bin/env python3
"""Run pinned HSFA program recovery with explicit, project-local paths."""
import argparse
import csv
import hashlib
import json
import os
from pathlib import Path
import sys
from verified_module import load_module

ROOT = Path(__file__).resolve().parents[1]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--work', type=Path, required=True)
    parser.add_argument('--module', choices=['ro3', 'ro5', 'ro9'], default='ro3')
    args = parser.parse_args()
    args.work = args.work.resolve()
    args.work.mkdir(parents=True, exist_ok=True)
    index = {'ro3': 253, 'ro5': 350, 'ro9': 544}[args.module]
    records = json.loads((ROOT / 'evidence/anthology_afs_manifest.json').read_text())
    record = next(r for r in records if r['index'] == index)
    module, source = load_module(index)
    if hashlib.sha256(source).hexdigest() != record['decoded_sha256']:
        raise ValueError('Verified source module changed')
    profile_name = module.with_name(args.module + '_usa_prog68k.bin')
    if not profile_name.exists() or profile_name.read_bytes() != source:
        profile_name.write_bytes(source)
    manifest = args.work / 'afs'
    manifest.mkdir(exist_ok=True)
    with (manifest / 'manifest.csv').open('w', newline='', encoding='utf-8') as f:
        writer = csv.DictWriter(f, fieldnames=['idx', 'offset', 'size', 'kind', 'name'])
        writer.writeheader()
        for r in records:
            writer.writerow(dict(idx=r['index'], offset=r['offset'], size=r['size'],
                                 kind='MWo3' if 'decoded_sha256' in r else 'DATA',
                                 name=r.get('module_name', '')))
    os.environ.update(MODULE=args.module, MEMMODE='cps2', EXTRACT_MODULES=str(module.parent),
                      XDATA=str(ROOT / 'cache/anthology/X_DATA.BIN'),
                      TRAVAIL=str(args.work), ANIM_CACHE=str(args.work / 'anims'))
    sys.path.insert(0, str(ROOT / 'third_party/hsfa/src/hsfa'))
    import assets_natifs
    assets_natifs.EXTRACT = str(manifest)
    assets_natifs.CACHE = assets_natifs.CACHE_ECRIT = str(args.work / 'anims')
    import census
    census.RO3 = str(module)
    import mame_test
    sys.argv = ['mame_test.py']
    mame_test.main()


if __name__ == '__main__':
    main()
