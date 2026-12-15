#!/usr/bin/env python3
"""Validate the original meter-list draw scope and explicit component owners."""
import hashlib
import json
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
def main():
    p=json.loads((ROOT/'reference/saturn_meter_layout.json').read_text());image=(ROOT/'cache/saturn/zero3/1STREAD.PRG').read_bytes()
    if hashlib.sha256(image).hexdigest()!=p['source_first_read_sha256']:raise ValueError('Different first-read program')
    at=p['context_address']-0x06008000;data=image[at:at+128];h=14695981039346656037
    for value in data:h=((h^value)*1099511628211)&((1<<64)-1)
    if data.hex()!=p['context_bytes'] or hashlib.sha256(data).hexdigest()!=p['context_sha256'] or h!=p['context_fnv64']:raise ValueError('Meter drawing context changed')
    for s in p['sites']:
        at=s['pc']-0x06008000
        if int.from_bytes(image[at:at+2],'big')!=s['word']:raise ValueError('Meter instruction changed')
    if len(p['owners'])!=44 or any(x not in [-1,0,1] for x in p['owners']):raise ValueError('Invalid meter ownership map')
    names={'ALPHA_METER_CONTEXT':p['context_address'],'ALPHA_METER_ROOT':p['descriptor_root'],'ALPHA_METER_BASE':p['descriptor_base'],
        'ALPHA_METER_ORIGIN_X':p['draw_origin_x'],'ALPHA_METER_BEGIN_PC':p['sites'][0]['pc'],'ALPHA_METER_BEGIN_WORD':p['sites'][0]['word'],
        'ALPHA_METER_END_PC':p['sites'][1]['pc'],'ALPHA_METER_END_WORD':p['sites'][1]['word']}
    text='/* Generated from original descriptor-list code and proven meter roles. */\n'
    text+=''.join(f'#define {name} 0x{value:08x}u\n' for name,value in names.items())
    text+=f'#define ALPHA_METER_CONTEXT_HASH UINT64_C({h})\n'
    inset=p['original_outer_frame_inset']
    if inset!=8:raise ValueError('Reverify original outer super-meter frame coordinates before changing the inset')
    text+=f'#define ALPHA_METER_OUTER_INSET {inset}\n'
    text+='static const signed char alpha_meter_owners[44]={'+','.join(map(str,p['owners']))+'};\n'
    (ROOT/'src/saturn/meter_layout.inc').write_text(text)
    print(json.dumps(dict(sites=2,mapped_components=sum(x>=0 for x in p['owners']),auxiliary_components_unchanged=sum(x<0 for x in p['owners']))))
if __name__=='__main__':main()
