#!/usr/bin/env python3
"""Validate the fixed native wait block against original bytes and actual fetches."""
import hashlib
import json
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
def main():
    policy=json.loads((ROOT/'reference/saturn_idle_wait.json').read_text());image=(ROOT/policy['source']).read_bytes()
    if hashlib.sha256(image).hexdigest()!=policy['source_sha256']:raise SystemExit('Original wait-loop source changed')
    actual={(r['physical_pc'],r['raw']) for r in map(json.loads,(ROOT/'cache/saturn/zero3/observed_ir.jsonl').read_text().splitlines())}
    for n,word in enumerate(policy['words']):
        pc=policy['pc']+n*2
        if int.from_bytes(image[pc-0x06008000:pc-0x06008000+2],'big')!=word or (pc,word) not in actual:raise SystemExit('Wait instruction lacks exact source and actual-fetch evidence')
    text=f"#define ALPHA_IDLE_PC 0x{policy['pc']:08x}u\nstatic const uint16_t alpha_idle_words[5]={{"+','.join(f'0x{w:04x}u' for w in policy['words'])+'};\n'
    (ROOT/'src/saturn/idle_wait.inc').write_text(text)
    main=json.loads((ROOT/'reference/saturn_main_idle_wait.json').read_text())
    if main['source']!=policy['source'] or main['source_sha256']!=policy['source_sha256']:raise SystemExit('Main wait source identity differs')
    for n,word in enumerate(main['words']):
        pc=main['pc']+n*2
        if int.from_bytes(image[pc-0x06008000:pc-0x06008000+2],'big')!=word or (pc,word) not in actual:raise SystemExit('Main wait instruction lacks exact source and actual-fetch evidence')
    offset=main['literal_pc']-0x06008000
    if int.from_bytes(image[offset:offset+4],'big')!=main['poll_address']:raise SystemExit('Main wait latch pointer changed')
    text=f"#define ALPHA_MAIN_IDLE_PC 0x{main['pc']:08x}u\n#define ALPHA_MAIN_IDLE_LITERAL 0x{main['literal_pc']:08x}u\n#define ALPHA_MAIN_IDLE_POLL 0x{main['poll_address']:08x}u\nstatic const uint16_t alpha_main_idle_words[4]={{"+','.join(f'0x{w:04x}u' for w in main['words'])+'};\n'
    (ROOT/'src/saturn/main_idle_wait.inc').write_text(text)
    print(json.dumps(dict(source_verified=True,actual_instructions_verified=9,runtime_decoder=False)))
if __name__=='__main__':main()
