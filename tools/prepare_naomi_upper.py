#!/usr/bin/env python3
"""Validate the supplied NAOMI Upper image and retain its exact boot sections.

Layout reference: Flycast core/hw/naomi/naomi_cart.h, RomBootID.
This extracts original input; it does not make the NAOMI card playable.
"""
import argparse
import hashlib
import json
from pathlib import Path
import struct

ROOT = Path(__file__).resolve().parents[1]
IMAGE_SHA256 = '270668c7d28ab3cc0bbf04aa4b13a58313b8bda9f1bff960f65dd806877bd9a2'
IMAGE_BYTES = 180355072
RAM_BASE = 0x0c000000
RAM_BYTES = 32 << 20


def boot_sections(header, image_size, test=False):
    if len(header) < 0x430 or header[:16] != b'NAOMI           ':
        raise ValueError('Missing or truncated NAOMI boot header')
    start = 0x3c0 if test else 0x360
    end = start + 8 * 12
    result = []
    for pos in range(start, end, 12):
        offset, address, size = struct.unpack_from('<III', header, pos)
        if offset == 0xffffffff:
            break
        physical = address & 0x1fffffff
        if not size or offset > image_size or size > image_size - offset:
            raise ValueError('Boot section lies outside the supplied image')
        if physical < RAM_BASE or physical >= RAM_BASE + RAM_BYTES or size > RAM_BASE + RAM_BYTES - physical:
            raise ValueError('Boot section lies outside NAOMI 32 MiB RAM')
        if any(physical < r['physical_address'] + r['bytes'] and r['physical_address'] < physical + size for r in result):
            raise ValueError('Overlapping boot sections')
        result.append({'rom_offset': offset, 'load_address': address,
                       'physical_address': physical, 'bytes': size})
    else:
        raise ValueError('Boot section table has no terminator')
    entry, = struct.unpack_from('<I', header, 0x424 if test else 0x420)
    physical_entry = entry & 0x1fffffff
    if entry & 1 or not any(r['physical_address'] <= physical_entry < r['physical_address'] + r['bytes'] for r in result):
        raise ValueError('Entry point is not aligned inside a loaded section')
    return entry, result


def prepare(image, output):
    with image.open('rb') as f:
        digest = hashlib.file_digest(f, 'sha256').hexdigest()
        f.seek(0)
        header = f.read(0x1000)
    size = image.stat().st_size
    if size != IMAGE_BYTES or digest != IMAGE_SHA256:
        raise ValueError('Supplied NAOMI Upper image differs from the retained input identity')
    report = {'input': {'name': image.name, 'bytes': size, 'sha256': digest},
              'ram_bytes': RAM_BYTES, 'source_header': 'RomBootID (Flycast)',
              'native_card_linked': False, 'boot_modes': {}}
    output.mkdir(parents=True, exist_ok=True)
    with image.open('rb') as f:
        for mode in ('game', 'test'):
            entry, sections = boot_sections(header, size, mode == 'test')
            for i, section in enumerate(sections):
                f.seek(section['rom_offset'])
                content = f.read(section['bytes'])
                if len(content) != section['bytes']:
                    raise ValueError('Short boot-section read')
                name = f'{mode}_{i}_{section["load_address"]:08x}.bin'
                (output / name).write_bytes(content)
                section.update(path=name, sha256=hashlib.sha256(content).hexdigest())
            report['boot_modes'][mode] = {'entry': entry, 'sections': sections}
    (output / 'boot_sections.json').write_text(json.dumps(report, indent=2) + '\n')
    return report


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--image', type=Path, default=ROOT.parent / 'upload/sfz3ugd.bin')
    parser.add_argument('--output', type=Path, default=ROOT / 'cache/naomi/upper')
    args = parser.parse_args()
    report = prepare(args.image, args.output)
    (ROOT / 'evidence/naomi_upper_boot_sections.json').write_text(json.dumps(report, indent=2) + '\n')
    print(json.dumps(report, indent=2))


if __name__ == '__main__':
    main()
