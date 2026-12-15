#!/usr/bin/env python3
"""Classify read-only original SH-2 fetch traces before static compilation."""
import collections
import hashlib
import json
from pathlib import Path
import subprocess
import struct

ROOT = Path(__file__).resolve().parents[1]


def main():
    out=Path('/tmp/alpha-saturn-reference')
    source=ROOT/'third_party/SaturnRecomp/external/sh2-recomp-core/common'
    executable=out/'trace-ir'
    subprocess.run(['cc','-std=gnu11','-O2','-I'+str(source),str(ROOT/'tools/saturn_trace_ir.c'),
                    str(source/'sh2_decoder.c'),'-o',str(executable)],check=True)
    trace=ROOT/'cache/oracle/saturn/zero3_code.trace'
    with trace.open('r') as stream:
        decoded=subprocess.run([str(executable)],stdin=stream,capture_output=True,text=True,check=True)
    rows=[json.loads(line) for line in decoded.stdout.splitlines()]
    bios=(ROOT/'cache/saturn/bios.bin').read_bytes()
    main=(ROOT/'cache/saturn/zero3/1STREAD.PRG').read_bytes()
    ip=(ROOT/'cache/saturn/zero3/IP.BIN').read_bytes()
    counts=collections.Counter();versions=collections.defaultdict(set);cores=collections.Counter()
    for row in rows:
        pc=row['pc']&0x07ffffff;op=row['raw'];group='RAM code: load/copy/overlay provenance required'
        if pc<0x100000:
            offset=pc&0x7ffff
            group='BIOS exact word' if struct.unpack_from('>H',bios,offset)[0]==op else 'BIOS mismatch'
        elif 0x06008000<=pc<0x06008000+len(main)-1 and struct.unpack_from('>H',main,pc-0x06008000)[0]==op:
            group='First-read exact word'
        elif 0x06002000<=pc<0x06002000+len(ip)-1 and struct.unpack_from('>H',ip,pc-0x06002000)[0]==op:
            group='IP exact word'
        row['physical_pc']=pc;row['provenance_class']=group
        counts[group]+=1;cores[str(row['core'])]+=1;versions[pc].add(op)
    report=dict(trace_sha256=hashlib.sha256(trace.read_bytes()).hexdigest(),records=len(rows),
                physical_pcs=len(versions),pcs_with_multiple_opcodes=sum(len(v)>1 for v in versions.values()),
                classifications=dict(counts),cores=dict(cores),invalid_decodes=sum(not r['valid'] for r in rows),
                source_scope='Original boot, introduction, mode/character selection, story, Ryu/Cody battle entry, player-two join and scripted Ryu/Ken match',
                static_native_game_built=False,word_match_is_not_full_module_identity=True,
                next='Identify copied/overlay code images and version identity before installing native dispatch')
    outpath=ROOT/'cache/saturn/zero3/observed_ir.jsonl'
    with outpath.open('w') as stream:
        for row in rows:stream.write(json.dumps(row,separators=(',',':'))+'\n')
    report['ir_path']=outpath.relative_to(ROOT).as_posix()
    report['ir_sha256']=hashlib.sha256(outpath.read_bytes()).hexdigest()
    (ROOT/'evidence/saturn_original_code_map.json').write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps(report,indent=2))


if __name__=='__main__':main()
