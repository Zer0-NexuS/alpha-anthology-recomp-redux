#!/usr/bin/env python3
"""Convert the checked HYPER VERSUS recovery to the native resource layout."""
import argparse
import hashlib
import json
from pathlib import Path
import shutil
import sys
import numpy as np

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT/'third_party/hsfa/src/hsfa'))
import cps2rom


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--assets', type=Path, required=True)
    parser.add_argument('--output', type=Path, default=ROOT/'build/runtime/hyper')
    args = parser.parse_args()
    out = args.output.resolve()
    out.mkdir(parents=True, exist_ok=True)
    work = args.assets/'hsfa-travail'
    recovery = work/'travail/mame_ro9'
    roms = {s:(work/'cache/arcade/sfa3ud'/('sz3.'+s)).read_bytes()
            for group in cps2rom.GROUPS for s in group}
    pixels = cps2rom.decode(roms).reshape(-1,2,8)
    packed = np.stack([np.packbits((pixels>>bit)&1, axis=-1)[...,0]
                       for bit in range(4)], axis=-1).astype(np.uint8)
    inverse = np.zeros_like(pixels)
    for bit in range(4):
        inverse |= np.unpackbits(packed[...,bit,None], axis=-1).astype(np.uint8)<<bit
    if not np.array_equal(inverse, pixels):
        raise ValueError('HYPER base graphics packing changed pixels')
    base = packed.tobytes()
    if len(base) != 0x2000000:
        raise ValueError('Unexpected HYPER base graphics size')
    graphics = bytearray(b'\xff')*0x4000000
    graphics[:len(base)] = base
    ranges = [(0, len(base))]
    for name, offset in [('hsfa_gfx.bin',0x2000000), ('hsfa_plans.bin',0x3000000)]:
        data = (recovery/name).read_bytes()
        if offset+len(data)>len(graphics) or any(offset<end and start<offset+len(data)
                                               for start,end in ranges):
            raise ValueError('HYPER graphics sections overlap or exceed their map')
        graphics[offset:offset+len(data)] = data
        ranges.append((offset, offset+len(data)))
    (out/'graphics.bin').write_bytes(graphics)
    shutil.copytree(recovery/'banques_hx', out/'tables', dirs_exist_ok=True)
    recovered = ROOT/'cache/anthology/recovered_ro9'
    for name in ['program.bin','program_extra.bin']:
        shutil.copy2(recovered/name, out/name)
    # The current HYPER path uses the original Anthology audio device.
    # Remove obsolete bring-up-only QSound/replay files from this game folder.
    for name in ['sound_program.bin','samples.bin','replay_samples.bin','replay_table.txt']:
        (out/name).unlink(missing_ok=True)
    result = {f.name:dict(bytes=f.stat().st_size, sha256=hashlib.sha256(f.read_bytes()).hexdigest())
              for f in out.iterdir() if f.is_file()}
    result.update(plane_byte_bases=[0x3000000,0x3400000,0x3A00000],
                  checked_base_pixels=pixels.size, original_anthology_audio=True,
                  scope='Distinct original HYPER VERSUS resources; disc music, native execution and behavior remain separate gates')
    (ROOT/'evidence/hyper_board_assets.json').write_text(json.dumps(result,indent=2)+'\n', encoding='utf-8')
    print(json.dumps(result,indent=2))


if __name__ == '__main__':
    main()
