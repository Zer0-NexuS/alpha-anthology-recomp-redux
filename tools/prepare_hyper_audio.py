#!/usr/bin/env python3
"""Retain verified original HYPER audio tables, MOMO banks and selected ADX.

Disc music is read directly from the CHD ISO view without expanding Y_DATA.
Packaging can stream the remaining verified tracks directly into its ZIP.
"""
import argparse
import hashlib
import json
from pathlib import Path
import struct

from chd_iso import ChdIso
from verified_module import load_module

ROOT = Path(__file__).resolve().parents[1]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--disc', type=Path, required=True)
    parser.add_argument('--output', type=Path, default=ROOT/'build/runtime/hyper/audio')
    parser.add_argument('--stream', type=int, action='append')
    args = parser.parse_args()
    args.output.mkdir(parents=True, exist_ok=True)
    records = {r['index']:r for r in json.loads((ROOT/'evidence/anthology_afs_manifest.json').read_text())}
    reference = json.loads((ROOT/'third_party/hyper_checkpoint_reference/analysis/audio/hyper_audio_manifest.json').read_text())
    _,module = load_module(544)
    if hashlib.sha256(module).hexdigest() != records[544]['decoded_sha256']:
        raise ValueError('HYPER audio mapping source changed')
    table = module[0x5CB300-0x1F0000:0x5D4300-0x1F0000]
    if len(table) != 4608*8 or any(table[r['command']*8:r['command']*8+8].hex()!=r['record']
                                  for r in reference['commands']):
        raise ValueError('HYPER original command-table mapping differs from supplied checkpoint')
    (args.output/'commands.bin').write_bytes(table)
    (args.output/'shouts.bin').write_bytes(module[0x5D4380-0x1F0000:0x5D4380-0x1F0000+0x48])
    if (args.output/'shouts.bin').stat().st_size != 0x48:
        raise ValueError('HYPER shout-table dimensions changed')
    retained = []
    with (ROOT/'cache/anthology/X_DATA.BIN').open('rb') as source:
        for index in range(313,347):
            record = records[index]
            source.seek(record['offset'])
            data = source.read(record['size'])
            if len(data)!=record['size'] or hashlib.sha256(data).hexdigest()!=record['sha256']:
                raise ValueError(f'Original HYPER X audio bank changed: {index}')
            path = args.output/f'X_{index:04d}.raw'
            path.write_bytes(data)
            retained.append(dict(index=index, bytes=len(data), sha256=record['sha256']))
    streams = {r['index']:r for r in reference['streams']}
    wanted = sorted(set(args.stream if args.stream is not None else [1,2,56]))
    if any(index not in streams for index in wanted):
        raise ValueError('Unknown original HYPER music index')
    disc = ChdIso(args.disc)
    try:
        y = next(e for e in disc.entries if e['path']=='/Y_DATA.BIN')
        for index in wanted:
            record = streams[index]
            data = disc.read(y['lba']*2048+record['offset'], record['size'])
            if len(data)!=record['size'] or hashlib.sha256(data).hexdigest()!=record['sha256']:
                raise ValueError(f'Original HYPER Y stream changed: {index}')
            (args.output/record['file']).write_bytes(data)
    finally:
        disc.fp.close()
    (args.output/'streams.json').write_text(json.dumps(list(streams.values()),indent=2)+'\n',encoding='utf-8')
    result = dict(module_sha256=records[544]['decoded_sha256'], command_rows=4608,
                  command_table_sha256=hashlib.sha256(table).hexdigest(),
                  supplied_command_rows_match=True, original_x_banks=retained,
                  retained_y_indices=wanted, complete_y_indices=sorted(streams),
                  complete_y_bytes=sum(r['size'] for r in streams.values()),
                  scope='Original compressed audio identity and routing data; native decoder/sequence/mix and cold snapshot acceptance remain separate checks')
    (ROOT/'evidence/hyper_original_audio_assets.json').write_text(json.dumps(result,indent=2)+'\n',encoding='utf-8')
    print(json.dumps({k:v for k,v in result.items() if k not in ['complete_y_indices','original_x_banks']},indent=2))


if __name__ == '__main__':
    main()
