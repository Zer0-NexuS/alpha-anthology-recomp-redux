#!/usr/bin/env python3
"""Validate the resident original player-bound context against actual fetches."""
import hashlib
import json
from pathlib import Path
import struct
ROOT=Path(__file__).resolve().parents[1]
def main():
    p=json.loads((ROOT/'reference/saturn_player_bounds.json').read_text());data=bytes.fromhex(p['context_bytes'])
    if len(data)!=64 or hashlib.sha256(data).hexdigest()!=p['context_sha256']:raise ValueError('Player context checksum changed')
    h=14695981039346656037
    for v in data:h=((h^v)*1099511628211)&((1<<64)-1)
    if h!=p['context_fnv64']:raise ValueError('Player context guard changed')
    windows=(ROOT/'cache/oracle/saturn/zero3_windows.bin').read_bytes();found=set()
    if not windows.startswith(b'SWIN0001') or (len(windows)-8)%84:raise ValueError('Invalid original windows')
    for offset in range(8,len(windows),84):
        core,pc,op,base,mismatch=struct.unpack_from('<5I',windows,offset)
        for site in p['sites']:
            if (pc&0x07ffffff,op)==(site['pc'],site['word']) and base==p['context_address']:
                if mismatch or windows[offset+20:offset+84]!=data:raise ValueError('Original fetch context changed')
                found.add(site['pc'])
    if found!={s['pc'] for s in p['sites']}:raise ValueError('Player policy lacks original actual-fetch evidence')
    names={'ALPHA_PLAYER_CONTEXT':p['context_address'],'ALPHA_PLAYER_CURRENT':p['current_entity_pointer'],
        'ALPHA_PLAYER_ONE':p['player_bases'][0],'ALPHA_PLAYER_TWO':p['player_bases'][1],
        'ALPHA_PLAYER_CAMERA_TABLE':p['camera_selector_table'],
        'ALPHA_PLAYER_DELTA_PC':p['sites'][0]['pc'],'ALPHA_PLAYER_DELTA_WORD':p['sites'][0]['word'],
        'ALPHA_PLAYER_WIDTH_PC':p['sites'][1]['pc'],'ALPHA_PLAYER_WIDTH_WORD':p['sites'][1]['word']}
    text='/* Generated from actual original overlay fetches, never guessed addresses. */\n'
    text+=''.join(f'#define {name} 0x{value:08x}u\n' for name,value in names.items())
    text+=f'#define ALPHA_PLAYER_CONTEXT_HASH UINT64_C({h})\n'
    (ROOT/'src/saturn/player_bounds.inc').write_text(text)
    print(json.dumps(dict(sites=len(found),context_sha256=p['context_sha256'])))
if __name__=='__main__':main()
