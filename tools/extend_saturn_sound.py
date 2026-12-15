#!/usr/bin/env python3
"""Close sound-driver control flow from saved original images and fetch traces.

This is an offline compiler input step, never a decoder in the player. Every
added entry retains a complete byte guard, including its original operands.
"""
import hashlib
import importlib.util
import json
from pathlib import Path

ROOT=Path(__file__).resolve().parents[1]

def main():
    spec=importlib.util.spec_from_file_location('sound_length_decoder',ROOT/'third_party/cps2recomp/tools/m68k.py')
    decoder=importlib.util.module_from_spec(spec);spec.loader.exec_module(decoder)
    ir=ROOT/'cache/saturn/zero3/sound_ir.jsonl'
    rows={(r['pc'],r['bytes']):r for r in map(json.loads,ir.read_text().splitlines())}
    before=len(rows);images=[]
    trace=ROOT/'cache/oracle/saturn/sound/mednafen_driver_actual_fetch.trace'
    for line in trace.read_text().splitlines():
        address,blob,cycle=line.split();pc=int(address,16);data=bytes.fromhex(blob)
        class Window:
            def __len__(self):return pc+len(data)
            def __getitem__(self,a):return data[a-pc]
        ins=decoder.decode(Window(),pc)
        if ins.text=='?' or ins.length!=len(data):raise ValueError('Independent sound operand decoder disagrees')
        rows.setdefault((pc,blob),dict(pc=pc,bytes=blob,length=len(data),description=ins.text,flow=ins.flow,first_observed_cycle=int(cycle),provenance='independent sound executor, current Mednafen main CPUs'))
    for image in sorted((ROOT/'cache/oracle/saturn/sound').glob('*.bin')):
        data=image.read_bytes()
        if hashlib.sha256(data).hexdigest()!=image.stem:raise ValueError('Original sound image hash changed')
        seeds={pc for pc,blob in rows if data[pc:pc+len(bytes.fromhex(blob))].hex()==blob}
        tables=[]
        # The driver's sound command vectors are consecutive four-byte
        # JMP d16(PC) trampolines. Include every vector, not just the commands
        # triggered by a particular controller recording.
        for pc in range(0,len(data)-8,2):
            if data[pc:pc+2]==data[pc+4:pc+6]==b'\x4e\xfa':
                seeds.update([pc,pc+4]);tables.append(pc)
        pending=list(seeds);seen=set();added=0
        while pending:
            pc=pending.pop()
            if pc in seen or pc<0 or pc&1 or pc>len(data)-10:continue
            seen.add(pc);ins=decoder.decode(data,pc)
            if ins.text=='?' or ins.length<2 or ins.length>10 or ins.length&1:continue
            blob=data[pc:pc+ins.length].hex();key=(pc,blob)
            if key not in rows:
                rows[key]=dict(pc=pc,bytes=blob,length=ins.length,description=ins.text,flow=ins.flow,provenance='offline control-flow closure',source_image_sha256=image.stem);added+=1
            if ins.target is not None:pending.append(ins.target)
            if ins.flow not in ('return','branch','jump','stop'):pending.append(pc+ins.length)
        images.append(dict(sha256=image.stem,bytes=len(data),seeds=len(seeds),vector_pairs=len(tables),visited=len(seen),added=added))
    if (0x1aee,'4efa07f6') not in rows:raise ValueError('Reported sound command vector is absent')
    ir.write_text(''.join(json.dumps(row,separators=(',',':'))+'\n' for _,row in sorted(rows.items())))
    report=dict(instruction_versions_before=before,instruction_versions_after=len(rows),added=len(rows)-before,images=images,original_trace_sha256=hashlib.sha256(trace.read_bytes()).hexdigest(),ir_sha256=hashlib.sha256(ir.read_bytes()).hexdigest(),reported_crash_vector=dict(pc='00001AEE',bytes='4efa07f6',target='000022E6',included=True),runtime_decoder_added=False,scope='Static driver closure; does not claim every possible dynamically generated code version')
    (ROOT/'evidence/saturn_sound_static_closure.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))

if __name__=='__main__':main()
