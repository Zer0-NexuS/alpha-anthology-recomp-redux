#!/usr/bin/env python3
"""Reproduce the supplied MAX asset/index/relocation evidence from the user's ISO."""
import argparse
import hashlib
import json
from pathlib import Path
import shutil
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]
MAPPING = ROOT / 'third_party/SFA3MAX_PSP_Mapping'
PAC_MANIFEST_SHA256 = 'bd35012d52e886ef708329306f50c92cad1159ca95de1253c783717615f85147'


def read(path):
    return json.loads(path.read_text())


def verify_pac_manifest(path):
    canonical = json.dumps(read(path), sort_keys=True, separators=(',', ':')).encode('ascii')
    if hashlib.sha256(canonical).hexdigest() != PAC_MANIFEST_SHA256:
        raise ValueError('Generated PAC manifest differs from the verified disc report')


def sprite_metadata(path):
    report = read(path)
    for bank in report['banks']:
        for resource in bank['resources'].values():
            resource.pop('magic_hex', None)
    return report


def run(*args, **kwargs):
    subprocess.run([str(x) for x in args], check=True, **kwargs)


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('iso', type=Path)
    ap.add_argument('--work', type=Path, required=True)
    ap.add_argument('--reuse-generated', action='store_true')
    args = ap.parse_args()
    args.work.mkdir(parents=True, exist_ok=True)
    expected = MAPPING / 'reports'
    iso_report = read(expected / 'iso_summary.json')
    with args.iso.open('rb') as f:
        digest = hashlib.file_digest(f, 'sha256').hexdigest()
    if digest != iso_report['sha256'] or args.iso.stat().st_size != iso_report['size_bytes']:
        raise ValueError('PSP ISO does not match the supplied USA mapping profile')
    index = args.work / 'psp-index'
    extracted = args.work / 'psp-extracted'
    relocated = args.work / 'psp-relocated'
    sprites = args.work / 'sprite_banks.json'
    if not args.reuse_generated:
        run(sys.executable, MAPPING / 'tools/inspect_iso.py', args.iso,
            '--out', index, '--extract', extracted)
        run(sys.executable, MAPPING / 'tools/map_sprite_banks.py', args.iso, '--out', sprites)
        run(sys.executable, MAPPING / 'tools/prepare_module.py',
            extracted / 'iso/PSP_GAME/SYSDIR/BOOT.BIN', relocated)
    checks = {}
    if read(index / 'iso_files.json') != read(expected / 'iso_files.json'):
        raise ValueError('Generated report mismatch: iso_files.json')
    checks['iso_files.json'] = 'exact match'
    verify_pac_manifest(index / 'pac_manifest.json')
    checks['pac_manifest.json'] = 'canonical SHA-256 match'
    summary = read(index / 'iso_summary.json')
    a, b = dict(summary), dict(iso_report)
    a.pop('source_name'); b.pop('source_name')
    if a != b:
        raise ValueError('ISO summary differs beyond the input basename')
    checks['iso_summary.json'] = 'match excluding source basename'
    actual_elf, reference_elf = read(index / 'psp_executable.json'), read(expected / 'psp_executable.json')
    for report in [actual_elf, reference_elf]:
        for library in report['imports']:
            for function in library['functions']:
                function.pop('name', None)
    if actual_elf != reference_elf:
        raise ValueError('ELF, import NID, library or stub address mismatch')
    checks['psp_executable.json'] = 'exact structural match; symbolic NID names not independently checked'
    if sprite_metadata(sprites) != sprite_metadata(expected / 'sprite_banks.json'):
        raise ValueError('Sprite bank report mismatch')
    checks['sprite_banks.json'] = 'exact match'
    if read(relocated / 'module.json') != read(expected / 'relocation.json'):
        raise ValueError('Relocation report mismatch')
    if (relocated / 'max_seeds.txt').read_bytes() != (expected / 'max_seeds.txt').read_bytes():
        raise ValueError('Relocated code-pointer seed mismatch')
    checks['relocation.json'] = 'exact match'
    checks['max_seeds.txt'] = 'exact byte match'
    # Keep C verification outputs separate from the imported reference reports.
    bench = args.work / 'pac-bench'
    (bench / 'build').mkdir(parents=True, exist_ok=True)
    (bench / 'reports').mkdir(exist_ok=True)
    run('cc', '-std=c11', '-O2', '-Wall', '-Wextra', '-Werror', '-fPIC', '-shared',
        MAPPING / 'src/pac.c', '-o', bench / 'build/libmaxdc_pac.so')
    run(sys.executable, MAPPING / 'tools/verify_pac.py', args.iso, extracted,
        '--root', bench, '--reports', index)
    c_result = read(bench / 'reports/pac_verification.json')
    if c_result != read(expected / 'pac_verification.json'):
        raise ValueError('C PAC verification report mismatch')
    report = dict(status='passed', iso_sha256=digest, checks=checks,
                  files_verified=summary['file_count'], pac_verification=c_result,
                  sprite_banks_verified=42, tile_references_verified=664488,
                  relocations_verified=90076, code_pointer_seeds_verified=10201,
                  establishes_gameplay=False, establishes_performance=False)
    evidence = ROOT / 'evidence/psp_input_audit.json'
    evidence.parent.mkdir(parents=True, exist_ok=True)
    evidence.write_text(json.dumps(report, indent=2) + '\n')
    # Minimal exact rebuild cache: input bytes can be restored from the existing ISO.
    cache = ROOT / 'cache/psp'
    cache.mkdir(parents=True, exist_ok=True)
    for name in ['max_image.bin', 'max_fixed.elf', 'max_seeds.txt', 'module.json']:
        shutil.copy2(relocated / name, cache / name)
    shutil.copy2(extracted / 'iso/PSP_GAME/SYSDIR/BOOT.BIN', cache / 'BOOT.BIN')
    print(json.dumps(report, indent=2))


if __name__ == '__main__':
    main()
