#!/usr/bin/env python3
"""Prepare real cursor inputs and inspect short-lived original roster trials."""
import argparse
import hashlib
import json
from pathlib import Path
from PIL import Image
ROOT=Path(__file__).resolve().parents[1]
def sha(path):return hashlib.sha256(path.read_bytes()).hexdigest()
def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('operation',choices=['prepare','inspect']);p.add_argument('--path',default='');p.add_argument('--prefix',type=Path,required=True);p.add_argument('--audio-frames',type=int,default=0);p.add_argument('--audio-sha',default='');a=p.parse_args()
    if not a.prefix.is_absolute() or not str(a.prefix).startswith('/tmp/alpha-saturn-roster/'):p.error('Use the dedicated developer trial directory')
    if a.operation=='prepare':
        if len(a.path)>24 or any(c not in 'UDLR' for c in a.path):p.error('Bounded cursor path required')
        buttons={'U':0x10,'D':0x20,'L':0x40,'R':0x80};rows=[]
        for c in a.path:rows.extend([f'2 {buttons[c]:04x} 0000','4 0000 0000'])
        rows.append('24 0000 0000');path=a.prefix.with_suffix('.seq');path.parent.mkdir(parents=True,exist_ok=True);path.write_text('\n'.join(rows)+'\n');print(json.dumps({'sequence':str(path)}));return
    status_path=Path(str(a.prefix)+'.status.json');status=json.loads(status_path.read_text())
    if not status['capture_ok'] or status['halted'] or status['viewport']['fault']:raise SystemExit('Roster trial stopped; retain its full diagnostics')
    high_path=Path(str(a.prefix)+'.high.bin');high=high_path.read_bytes();base=0x5dbe4
    x=int.from_bytes(high[base+16:base+20],'big',signed=True);y=int.from_bytes(high[base+20:base+24],'big',signed=True)
    if x&65535 or y&65535 or not 0<=x>>16<=6 or not 0<=y>>16<=6:raise SystemExit('Trial left the expected original character-selection grid')
    image=Image.open(Path(str(a.prefix)+'.png')).convert('RGBA');portrait=image.crop((20,40,84,180))
    files=[]
    for suffix in ['.high.bin','.low.bin','.cart.bin','.render.bin']:
        f=Path(str(a.prefix)+suffix);files.append({'name':f.name,'bytes':f.stat().st_size,'sha256':sha(f)})
    row=dict(cursor=[x>>16,y>>16],key=f'{x>>16},{y>>16}',path=a.path,source_state_sha256=status['state_sha256'],status=status,
        p1_select_bytes=high[base:base+256].hex(),portrait_sha256=hashlib.sha256(portrait.tobytes()).hexdigest(),
        image=str(a.prefix)+'.png',source_image=str(a.prefix)+'.source.png',audio_frames=a.audio_frames,audio_sha256=a.audio_sha,
        raw_diagnostics=files,raw_diagnostics_removed_after_hash=True)
    Path(str(a.prefix)+'.probe.json').write_text(json.dumps(row,indent=2)+'\n')
    for suffix in ['.high.bin','.low.bin','.cart.bin','.render.bin']:Path(str(a.prefix)+suffix).unlink()
    print(json.dumps({'key':row['key'],'cursor':row['cursor'],'portrait_sha256':row['portrait_sha256'],'metadata':str(a.prefix)+'.probe.json','path':a.path}))
if __name__=='__main__':main()
