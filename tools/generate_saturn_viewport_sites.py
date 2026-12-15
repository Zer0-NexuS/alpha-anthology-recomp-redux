#!/usr/bin/env python3
"""Validate resident sprite-culling instruction contexts before native hooks."""
import hashlib
import json
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
def main():
    policy=json.loads((ROOT/'reference/saturn_viewport_culling.json').read_text())
    image=(ROOT/'cache/saturn/zero3/1STREAD.PRG').read_bytes()
    if hashlib.sha256(image).hexdigest()!=policy['source_first_read_sha256']:raise ValueError('Different first-read image')
    rows=[]
    for site in policy['sites']:
        pc=site['pc'];raw=site['word'];offset=pc-0x06008000
        if (int.from_bytes(image[offset:offset+2],'big')!=raw or raw>>12!=3 or raw&15!=3 or
            (raw>>8)&15!=site['n'] or (raw>>4)&15!=site['m']):raise ValueError('Culling instruction changed')
        start=site['context_address']-0x06008000;data=image[start:start+64]
        if len(data)!=64 or hashlib.sha256(data).hexdigest()!=site['context_sha256']:raise ValueError('Culling code context changed')
        rows.append(' {%su,%su,%su,%su,%su,%su,UINT64_C(%s),%s},\n'%(pc,raw,site['n'],site['m'],int(site['side']=='right'),site['context_address'],site['context_fnv64'],site['expected_bound']))
    if len(rows)!=8:raise ValueError('Expected four paired horizontal culling checks')
    text='/* Generated from independently verified resident code contexts. */\nstatic const alpha_cull_site alpha_cull_sites[]={\n'+''.join(rows)+'};\n'
    (ROOT/'src/saturn/viewport_sites.inc').write_text(text)
    print(json.dumps(dict(sites=len(rows),first_read_sha256=policy['source_first_read_sha256'])))
if __name__=='__main__':main()
