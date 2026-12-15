#!/usr/bin/env python3
"""Generate guarded loader boundaries from the exact original first-read image."""
import hashlib
import json
from pathlib import Path

ROOT=Path(__file__).resolve().parents[1]
def fnv(data):
    value=14695981039346656037
    for byte in data:value=((value^byte)*1099511628211)&((1<<64)-1)
    return value
def main():
    policy=json.loads((ROOT/'reference/saturn_loading.json').read_text())
    image=(ROOT/policy['source']).read_bytes()
    if hashlib.sha256(image).hexdigest()!=policy['source_sha256']:raise SystemExit('Original loader image changed')
    def context(address,size):
        offset=address-0x06008000
        if offset<0 or offset+size>len(image):raise SystemExit('Loader context outside source image')
        return image[offset:offset+size]
    data=context(policy['context_address'],policy['context_bytes'])
    if hashlib.sha256(data).hexdigest()!=policy['context_sha256'] or fnv(data)!=policy['context_fnv1a64']:raise SystemExit('CD loader context changed')
    screen=policy['screen_context'];screen_hash=fnv(context(screen['start'],screen['bytes']))
    if screen_hash!=screen['fnv1a64']:raise SystemExit('Loading screen context changed')
    for row in policy['screen_sites']:
        if int.from_bytes(context(row['pc'],2),'big')!=row['word']:raise SystemExit('Loading screen instruction changed')
    text=(f"#define ALPHA_LOAD_CALLER 0x{policy['command_return_pc']:08x}u\n"
        f"#define ALPHA_LOAD_CONTEXT 0x{policy['context_address']:08x}u\n"
        f"#define ALPHA_LOAD_CONTEXT_BYTES {policy['context_bytes']}u\n"
        f"#define ALPHA_LOAD_CONTEXT_HASH UINT64_C({fnv(data)})\n"
        f"#define ALPHA_LOAD_SCREEN_ENTRY 0x{policy['screen_sites'][0]['pc']:08x}u\n"
        f"#define ALPHA_LOAD_SCREEN_RETURN 0x{policy['screen_sites'][1]['pc']:08x}u\n"
        f"#define ALPHA_LOAD_SCREEN_BYTES {screen['bytes']}u\n"
        f"#define ALPHA_LOAD_SCREEN_HASH UINT64_C({screen_hash})\n")
    (ROOT/'src/saturn/loading_policy.inc').write_text(text)
    print(json.dumps(dict(source_verified=True,cd_context_bytes=len(data),screen_context_bytes=screen['bytes'])))
if __name__=='__main__':main()
