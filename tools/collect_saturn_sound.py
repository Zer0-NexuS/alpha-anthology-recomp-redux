#!/usr/bin/env python3
"""Decode complete original operand-fetch records for static sound compilation."""
import hashlib
import importlib.util
import json
from pathlib import Path

ROOT=Path(__file__).resolve().parents[1]

class Window:
    def __init__(self,pc,data):self.pc,self.data=pc,data
    def __len__(self):return self.pc+len(self.data)
    def __getitem__(self,address):return self.data[address-self.pc]

def main():
    trace=ROOT/'cache/oracle/saturn/sound/actual_fetch.trace'
    spec=importlib.util.spec_from_file_location('alpha_sound_length_decoder',ROOT/'third_party/cps2recomp/tools/m68k.py')
    decoder=importlib.util.module_from_spec(spec);spec.loader.exec_module(decoder)
    rows={}
    for line in trace.read_text().splitlines():
        address,hexbytes,cycle=line.split();pc=int(address,16);data=bytes.fromhex(hexbytes)
        instruction=decoder.decode(Window(pc,data),pc)
        if instruction.text=='?' or instruction.length!=len(data):
            raise ValueError(f'Independent decoder disagrees with actual operand fetch at {pc:08x}')
        rows.setdefault((pc,hexbytes),dict(pc=pc,bytes=hexbytes,length=len(data),
            description=instruction.text,flow=instruction.flow,first_observed_cycle=int(cycle)))
    if not rows:raise ValueError('Empty actual sound fetch trace')
    ir=ROOT/'cache/saturn/zero3/sound_ir.jsonl'
    ir.write_text(''.join(json.dumps(row,separators=(',',':'))+'\n' for _,row in sorted(rows.items())))
    report_path=ROOT/'evidence/saturn_sound_code_map.json'
    report=json.loads(report_path.read_text()) if report_path.exists() else {}
    report.update(actual_fetch_trace=str(trace.relative_to(ROOT)),actual_fetch_trace_sha256=hashlib.sha256(trace.read_bytes()).hexdigest(),
        actual_fetch_length_validation_pending=False,actual_fetch_lengths_match_independent_decoder=True,
        complete_actual_instruction_versions=len(rows),source_ir_sha256=hashlib.sha256(ir.read_bytes()).hexdigest())
    report_path.write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k!='reset_images'},indent=2))

if __name__=='__main__':main()
