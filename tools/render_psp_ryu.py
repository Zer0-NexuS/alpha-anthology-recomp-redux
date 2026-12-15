#!/usr/bin/env python3
"""Render the three documented Ryu source frames, preserving every source pixel."""
import argparse
import hashlib
import json
from pathlib import Path
import struct
import sys

from PIL import Image, ImageDraw, ImageFont

ROOT = Path(__file__).resolve().parents[1]
MAPPING = ROOT / 'third_party/SFA3MAX_PSP_Mapping'
sys.path.insert(0, str(MAPPING / 'tools'))
from assets import read_pac, decode_bank


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('pac', type=Path)
    ap.add_argument('--palette', type=int, default=0)
    args = ap.parse_args()
    report = json.loads((MAPPING / 'reports/sprite_banks.json').read_text())['banks'][0]
    if hashlib.sha256(args.pac.read_bytes()).hexdigest() != report['sha256']:
        raise ValueError('Ryu PAC hash mismatch')
    resources = dict(read_pac(args.pac))
    tiles = decode_bank(resources[0x200000])
    colors = resources[0x400000][args.palette * 32:args.palette * 32 + 32]
    if len(colors) != 32:
        raise ValueError('Palette out of range')
    palette = []
    for i, (word,) in enumerate(struct.iter_unpack('<H', colors)):
        channels = [(word >> shift) & 31 for shift in [0, 5, 10]]
        palette.append(tuple((v << 3) | (v >> 2) for v in channels) + (0 if i == 0 else 255,))
    frames = []
    out = ROOT / 'evidence/psp_ryu'
    out.mkdir(parents=True, exist_ok=True)
    for frame in report['ryu_idle_frames']:
        image = Image.new('RGBA', (frame['width_in_cells'] * 32, frame['height_in_cells'] * 32))
        for cell in frame['occupied_cells']:
            for k, index in enumerate(cell['tile_indices']):
                tile = tiles[index]
                tile_image = Image.new('RGBA', (16, 16))
                tile_image.putdata([palette[(tile[n // 2] >> (4 * (n & 1))) & 15] for n in range(256)])
                x = cell['column'] * 32 + (k // 2) * 16
                y = cell['row'] * 32 + (k % 2) * 16
                image.paste(tile_image, (x, y))
        image.save(out / f'Ryu_Idle_{frame["frame_index"]}_1x.png')
        frames.append(image)
    # Proof presentation only. This canvas is not a capture of running PSP code.
    canvas = Image.new('RGB', (1920, 1080), '#101827')
    draw = ImageDraw.Draw(canvas)
    try:
        title = ImageFont.truetype('/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf', 40)
        label = ImageFont.truetype('/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf', 25)
    except OSError:
        title = label = ImageFont.load_default()
    draw.text((80, 60), 'SFA3 MAX / VERIFIED SOURCE FRAME ASSEMBLY', fill='#ffffff', font=title)
    draw.text((80, 122), 'ULUS10062 | Ryu bank 00 | PAL4 | palette 0 | nearest-neighbor 4x', fill='#91b2d3', font=label)
    for i, image in enumerate(frames):
        x = 140 + 570 * i
        y = 300
        enlarged = image.resize((image.width * 4, image.height * 4), Image.Resampling.NEAREST)
        draw.rectangle((x - 30, y - 30, x + 420, y + 540), fill='#1b293b')
        canvas.paste(enlarged, (x, y), enlarged)
        draw.text((x, 875), f'FRAME {i} / {image.width} x {image.height} source pixels', fill='#ffffff', font=label)
    draw.text((80, 980), 'Decoded from the supplied ISO. Asset proof, not running gameplay. In-game palette selection remains to verify.', fill='#91b2d3', font=label)
    canvas.save(out / 'SFA3MAX_Ryu_Source_Frame_Proof_1080p.png')
    audit = dict(source_pac_sha256=report['sha256'], palette_index=args.palette,
                 frames=len(frames), asset_scale='1:1', proof_scale='4x nearest neighbor',
                 establishes_gameplay=False, in_game_palette_selection_verified=False)
    (out / 'render.json').write_text(json.dumps(audit, indent=2) + '\n')
    print(json.dumps(audit, indent=2))


if __name__ == '__main__':
    main()
