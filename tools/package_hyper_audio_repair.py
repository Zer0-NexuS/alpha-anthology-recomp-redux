#!/usr/bin/env python3
"""Package every required original HYPER Y stream into ordinary repair ZIPs.

Read the original CHD directly; never expand its ISO or its full Y_DATA.BIN.
Each ZIP contains the final installation paths and an exact SHA-256 manifest.
"""
import argparse
import hashlib
import json
from pathlib import Path
import re
import zipfile

from chd_iso import ChdIso

ROOT = Path(__file__).resolve().parents[1]
PREFIX = 'data/hyper/audio/'


def digest(path):
    with path.open('rb') as source:
        return hashlib.file_digest(source, 'sha256').hexdigest()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--disc', type=Path, required=True)
    parser.add_argument('--output-dir', type=Path, required=True)
    parser.add_argument('--part', type=int, required=True)
    args = parser.parse_args()
    streams = json.loads((ROOT/'build/runtime/hyper/audio/streams.json').read_text())
    baseline = json.loads((ROOT/'evidence/pa009_base_manifest.json').read_text())
    expected = {r['path']:r for r in baseline['files'] if r['path'].endswith('.adx')}
    actual = {PREFIX+r['file']:{'path':PREFIX+r['file'], 'bytes':r['size'], 'sha256':r['sha256']}
              for r in streams}
    if len(streams) != 559 or len(actual) != 559 or actual != expected:
        raise ValueError('Original music catalog differs from the retained complete build manifest')
    if sum(r['size'] for r in streams) != 1740003638:
        raise ValueError('Original music byte total differs')
    if any(not re.fullmatch(r'Y_[0-9]{4}\.adx', r['file']) for r in streams):
        raise ValueError('Unexpected original music filename')
    groups = []
    group, used = [], 0
    for r in sorted(streams, key=lambda r:r['index']):
        if group and used+r['size'] > 384*1024*1024:
            groups.append(group)
            group, used = [], 0
        group.append(r)
        used += r['size']
    if group:
        groups.append(group)
    if len(groups) != 5 or not 1 <= args.part <= len(groups):
        raise ValueError('Unexpected audio repair partition')
    selected = groups[args.part-1]
    name = f'PA009_Update_03_Audio_Part{args.part}.zip'
    args.output_dir.mkdir(parents=True, exist_ok=True)
    output = args.output_dir/name
    partial = output.with_suffix('.partial.zip')
    records = [actual[PREFIX+r['file']] for r in selected]
    manifest = {'repair':'PA009 complete original Y audio', 'repair_number':3,
                'part':args.part, 'total_parts':len(groups),
                'complete_catalog_files':559, 'complete_catalog_bytes':1740003638,
                'files':records, 'executable_included':False,
                'windows_gameplay_verified':False}
    readme = f'''PA009 UPDATE 03 - COMPLETE ORIGINAL HYPER Y AUDIO

This is part {args.part} of {len(groups)}. Download and extract ALL FIVE ZIPs
into your CURRENT game folder: the folder containing AlphaAnthology.exe.
Allow the data folders to merge and replace matching audio files.
Do not create a separate destination for each ZIP. No joining tool is needed.

All five ZIPs together contain every required original Y_*.adx file: 559 files,
1,740,003,638 original bytes. They belong in data/hyper/audio/.
Part 1 contains Y_0002.adx, the entry music named in the error log.
This set supplies actual audio, including any files absent from your install.

Keep the executable from Update 02; this repair does not replace programs,
settings, saves, other games or artwork. Its runtime log still says update-2.
After extracting all five parts, start HYPER and test Versus and Training.
Windows gameplay and full-project acceptance remain pending.
'''
    disc = ChdIso(args.disc)
    try:
        y = next(r for r in disc.entries if r['path'] == '/Y_DATA.BIN')
        with zipfile.ZipFile(partial, 'w', zipfile.ZIP_DEFLATED,
                             compresslevel=6, allowZip64=True) as archive:
            for n, r in enumerate(selected, 1):
                data = disc.read(y['lba']*2048+r['offset'], r['size'])
                if len(data) != r['size'] or hashlib.sha256(data).hexdigest() != r['sha256']:
                    raise ValueError('Original Y audio identity differs: '+r['file'])
                if len(data) < 24 or data[:2] != b'\x80\x00':
                    raise ValueError('Original ADX header differs: '+r['file'])
                archive.writestr(PREFIX+r['file'], data)
                if n % 20 == 0 or n == len(selected):
                    print(f'Part {args.part}/5: {n}/{len(selected)} exact original Y files packaged', flush=True)
            archive.writestr(f'PA009_AUDIO_PART_{args.part}.json', json.dumps(manifest, indent=2)+'\n')
            archive.writestr(f'README_AUDIO_PART_{args.part}.txt', readme)
    finally:
        disc.fp.close()
    with zipfile.ZipFile(partial) as archive:
        wanted = {r['path'] for r in records}
        names = archive.namelist()
        if len(names) != len(set(names)) or {n for n in names if n.endswith('.adx')} != wanted:
            raise ValueError('Audio repair membership differs')
        for r in records:
            data = archive.read(r['path'])  # ZIP CRC checked during each read.
            if len(data) != r['bytes'] or hashlib.sha256(data).hexdigest() != r['sha256']:
                raise ValueError('Delivered audio identity differs: '+r['path'])
        for n in names:
            if n not in wanted:
                archive.read(n)
    if partial.stat().st_size > 512*1024*1024:
        raise ValueError('Audio ZIP exceeds the transfer limit')
    partial.replace(output)
    result = dict(manifest, path=str(output.resolve()), bytes=output.stat().st_size,
                  sha256=digest(output), zip_crc_verified=True,
                  every_original_sha256_verified=True)
    report = ROOT/'evidence/pa009_audio_repair.json'
    previous = json.loads(report.read_text()) if report.exists() else {'repair_number':3, 'parts':{}}
    previous['parts'][str(args.part)] = result
    report.write_text(json.dumps(previous, indent=2)+'\n')
    print(json.dumps({k:v for k,v in result.items() if k != 'files'}, indent=2), flush=True)


if __name__ == '__main__':
    main()
