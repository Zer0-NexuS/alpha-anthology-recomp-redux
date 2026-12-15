#!/usr/bin/env python3
"""Recover the USA Anthology carousel textures, preserving native artwork."""
import argparse
import hashlib
import json
from pathlib import Path
import struct
from io import BytesIO

from audit_anthology import mwo3_decode

ROOT = Path(__file__).resolve().parents[1]


def source_rgba(path):
    from PIL import Image
    data = path.read_bytes()
    if data.startswith(b'\x89PNG\r\n\x1a\n'):
        # One supplied logo contains a large compressed EXIF text profile.
        # Decode only the original PNG image/alpha chunks; retain the supplied
        # file unchanged and do not resample or recolor its pixels.
        image_data = bytearray(data[:8]); pos = 8
        while pos < len(data):
            if pos+12 > len(data):
                raise ValueError('Truncated PNG chunk')
            length = struct.unpack_from('>I', data, pos)[0]
            end = pos+length+12
            if end > len(data):
                raise ValueError('PNG chunk extends beyond source')
            if data[pos+4:pos+8] in (b'IHDR', b'PLTE', b'IDAT', b'tRNS', b'IEND'):
                image_data.extend(data[pos:end])
            pos = end
        return Image.open(BytesIO(bytes(image_data))).convert('RGBA')
    return Image.open(path).convert('RGBA')


def tim2_rgba(data):
    if data[:8] != b'TIM2\x04\0\x01\0' or len(data) < 64:
        raise ValueError('Expected one TIM2 picture')
    total, clut, image_bytes, header, colors, fmt, mips, ct, kind, w, h = struct.unpack_from('<IIIHHBBBBHH', data, 16)
    if not (0 < w <= 4096 and 0 < h <= 4096) or clut or colors or mips != 1:
        raise ValueError('Unsupported menu texture layout')
    start = 16 + header
    if start + image_bytes > len(data) or 16 + total > len(data):
        raise ValueError('TIM2 picture extends past its container')
    if kind == 3 and image_bytes == w*h*4:
        rgba = bytearray(data[start:start+image_bytes])
        for i in range(3, len(rgba), 4):
            rgba[i] = min(255, (rgba[i]*255+64)//128)  # GS full opacity is 0x80.
    elif kind == 1 and image_bytes == (w*h*2+15)//16*16:
        rgba = bytearray()
        for (v,) in struct.iter_unpack('<H', data[start:start+w*h*2]):
            rgb = [(v >> shift) & 31 for shift in (0, 5, 10)]
            rgba.extend([*(x << 3 | x >> 2 for x in rgb), 255 if v & 0x8000 else 0])
    else:
        raise ValueError('Unsupported menu pixel encoding')
    return w, h, bytes(rgba)


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--output', type=Path, default=ROOT/'cache/menu')
    args = ap.parse_args()
    entries = json.loads((ROOT/'evidence/anthology_afs_manifest.json').read_text())
    entry = entries[199]  # b_USA menu's locale table at file 0xC9A0 selects e199.
    with (ROOT/'cache/anthology/X_DATA.BIN').open('rb') as f:
        f.seek(entry['offset']); raw = f.read(entry['size'])
    if hashlib.sha256(raw).hexdigest() != entry['sha256']:
        raise ValueError('USA menu source fingerprint differs')
    data = mwo3_decode(raw)
    if data[:8] != b'MOMO\x09\0\0\0':
        raise ValueError('Expected nine USA menu pictures')
    names = ['heading', 'left', 'right', 'alpha', 'alpha2', 'alpha2gold', 'alpha3', 'gemfighter', 'hdd-install']
    args.output.mkdir(parents=True, exist_ok=True)
    manifest = {'source': 'X_DATA.BIN entry 199', 'source_sha256': entry['sha256'],
                'decoded_sha256': hashlib.sha256(data).hexdigest(),
                'alpha': 'PS2 0..128 mapped to 0..255; RGB5 expanded by bit replication', 'files': []}
    for i, name in enumerate(names):
        offset, size = struct.unpack_from('<II', data, 8+i*8)
        if offset < 8+9*8 or offset+size > len(data):
            raise ValueError('Menu picture span invalid')
        w, h, rgba = tim2_rgba(data[offset:offset+size])
        payload = b'AAMENU1\0' + struct.pack('<II', w, h) + rgba
        path = args.output/(name+'.rgba'); path.write_bytes(payload)
        manifest['files'].append({'name': path.name, 'picture': i, 'width': w, 'height': h,
                                  'bytes': len(payload), 'sha256': hashlib.sha256(payload).hexdigest()})
    # User-approved art/logos are separate textures. The frontend applies the
    # same art-panel and lower-logo layout as the original Anthology cards.
    source_folder = ROOT/'cache/menu-sources'
    approved_sources=json.loads((source_folder/'manifest.json').read_text())
    for entry in approved_sources:
        source_path = source_folder/entry['name'];expected = entry['source_sha256']
        if hashlib.sha256(source_path.read_bytes()).hexdigest() != expected:
            raise ValueError('Approved card source artwork fingerprint differs')
        image = source_rgba(source_path);w, h = image.size
        payload = b'AAMENU1\0' + struct.pack('<II', w, h) + image.tobytes()
        path = args.output/(source_path.stem+'.rgba');path.write_bytes(payload)
        manifest['files'].append({'name': path.name, 'source': entry['name'],
                                 'source_sha256': expected, 'width': w, 'height': h,
                                 'bytes': len(payload), 'sha256': hashlib.sha256(payload).hexdigest()})
    (args.output/'max-picture.rgba').unlink(missing_ok=True)
    (args.output/'manifest.json').write_text(json.dumps(manifest, indent=2)+'\n')
    print(json.dumps({'original_textures': len(names), 'approved_user_textures': len(approved_sources), 'output': str(args.output), 'status': 'recovered'}, indent=2))


if __name__ == '__main__':
    main()
