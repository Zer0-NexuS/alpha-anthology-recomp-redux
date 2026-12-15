#!/usr/bin/env python3
"""Convert verified Upper recovery assets to the native board layout."""
import argparse
import hashlib
import json
from pathlib import Path
import shutil
import sys
import numpy as np

ROOT = Path(__file__).resolve().parents[1]

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--assets',type=Path,required=True)
    p.add_argument('--output',type=Path,required=True)
    a=p.parse_args();a.output.mkdir(parents=True,exist_ok=True)
    w=a.assets/'hsfa-travail';m=w/'travail/mame_ro5'
    sys.path.insert(0,str(ROOT/'third_party/hsfa/src/hsfa'))
    import cps2rom
    roms={s:(w/'cache/arcade/sfa3ud'/('sz3.'+s)).read_bytes() for group in cps2rom.GROUPS for s in group}
    pixels=cps2rom.decode(roms).reshape(-1,2,8)
    packed=np.stack([np.packbits((pixels>>bit)&1,axis=-1)[...,0] for bit in range(4)],axis=-1).astype(np.uint8).tobytes()
    if len(packed)!=0x2000000:raise ValueError('Unexpected base graphics size')
    graphics=bytearray(b'\xff')*0x4000000;graphics[:len(packed)]=packed
    ranges=[(0,len(packed))]
    for name,offset in [('hsfa_gfx.bin',0x2000000),('hsfa_plans.bin',0x3000000)]:
        data=(m/name).read_bytes()
        if offset+len(data)>len(graphics) or any(offset<end and start<offset+len(data) for start,end in ranges):
            raise ValueError('Upper graphics sections overlap or exceed native graphics')
        graphics[offset:offset+len(data)]=data;ranges.append((offset,offset+len(data)))
    (a.output/'graphics.bin').write_bytes(graphics)
    sound=w/'travail/agent_son_ro5/hybride/roms_upper'
    (a.output/'sound_program.bin').write_bytes(b''.join((sound/f'hx3.{s}').read_bytes() for s in ['01','02']))
    samples=np.frombuffer(b''.join((sound/f'hx3.{s}m').read_bytes() for s in ['11','12','13','14']),np.uint8)
    (a.output/'samples.bin').write_bytes(samples.reshape(-1,2)[:,::-1].tobytes())
    shutil.copytree(m/'banques_hx',a.output/'tables',dirs_exist_ok=True)
    recovered=ROOT/'cache/anthology/recovered_ro5'
    for name in ['program.bin','program_extra.bin']:shutil.copy2(recovered/name,a.output/name)
    # The independent recovery invocation and complete asset pipeline must agree.
    names=['sz3ud.03c','sz3ud.04c','sz3.05c','sz3.06c','sz3.07c','sz3.08c','sz3.09c','sz3.10b']
    sw=b''.join((m/'roms_ro5/sfa3ud'/n).read_bytes() for n in names)
    expected=bytearray(len(sw));expected[::2]=sw[1::2];expected[1::2]=sw[::2]
    if bytes(expected)!=(a.output/'program.bin').read_bytes():raise ValueError('Upper program recovery differs between invocations')
    result={f.name:dict(bytes=f.stat().st_size,sha256=hashlib.sha256(f.read_bytes()).hexdigest()) for f in a.output.iterdir() if f.is_file()}
    result.update(plane_byte_bases=[0x3000000,0x3400000,0x3A00000],independent_program_recoveries_match=True,
                  scope='Distinct Upper graphics/sound/program; native execution remains the next gate')
    (ROOT/'evidence/upper_board_assets.json').write_text(json.dumps(result,indent=2)+'\n')
    print(json.dumps(result,indent=2))

if __name__=='__main__':main()
