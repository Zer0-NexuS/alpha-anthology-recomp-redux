#!/usr/bin/env python3
"""Correlate original RAM instruction windows with exact retained disc images.

Window matches infer candidate load bases. They do not certify a whole loaded
module or authorize runtime dispatch until a complete image has been verified.
"""
import argparse
import collections
import hashlib
import json
from pathlib import Path
import struct

ROOT=Path(__file__).resolve().parents[1]
RECORD=struct.Struct('<5I64s')


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--windows',type=Path,required=True)
    p.add_argument('--report',type=Path,default=ROOT/'evidence/saturn_overlay_candidates.json')
    a=p.parse_args();raw=a.windows.read_bytes()
    if raw[:8]!=b'SWIN0001' or (len(raw)-8)%RECORD.size:
        raise ValueError('Invalid or incomplete original window trace')
    unique={};cache_differences=0;records=0
    for offset in range(8,len(raw),RECORD.size):
        core,pc,op,base,different,data=RECORD.unpack_from(raw,offset);records+=1
        if core>1 or pc&1 or op>65535 or base&63 or not base<=pc&0x07ffffff<base+64:
            raise ValueError('Malformed original instruction window')
        if different:
            cache_differences+=1;continue
        key=(base,data)
        if key not in unique:unique[key]=set()
        unique[key].add((core,pc,op))
    queries=collections.defaultdict(set)
    for base,data in unique:queries[data[:16]].add(data)
    paths=[ROOT/'cache/saturn/bios.bin',ROOT/'cache/saturn/zero3/IP.BIN']
    paths+=sorted((ROOT/'cache/saturn/zero3').glob('*.PRG'))
    paths+=sorted((ROOT/'cache/saturn/zero3').glob('*.Z'))
    images={}
    for path in paths:
        data=path.read_bytes();digest=hashlib.sha256(data).hexdigest()
        if digest not in images:images[digest]=dict(data=data,paths=[])
        images[digest]['paths'].append(path.relative_to(ROOT).as_posix())
    matches=collections.defaultdict(list)
    for digest,image in images.items():
        data=image['data']
        for offset in range(0,len(data)-63,2):
            q=queries.get(data[offset:offset+16])
            if q and data[offset:offset+64] in q:matches[data[offset:offset+64]].append((digest,offset))
    candidates=collections.defaultdict(lambda:dict(windows=set(),instructions=set()))
    unmatched=0;ambiguous=0
    for (base,data),instructions in unique.items():
        found=matches.get(data,[])
        if not found:unmatched+=1
        if len(found)>1:ambiguous+=1
        for digest,offset in found:
            load=base-offset
            if load<0 or load&1:continue
            key=(digest,load)
            candidates[key]['windows'].add(base)
            candidates[key]['instructions'].update(instructions)
    selected=[]
    for (digest,load),row in candidates.items():
        bases=row['windows']
        if len(bases)<2 or max(bases)-min(bases)<64:continue
        selected.append(dict(image_sha256=digest,source_files=images[digest]['paths'],
            candidate_load_base=f'0x{load:08x}',image_bytes=len(images[digest]['data']),
            distinct_windows=len(bases),observed_instruction_versions=len(row['instructions']),
            first_window=f'0x{min(bases):08x}',last_window=f'0x{max(bases):08x}',
            full_loaded_image_verified=False))
    selected.sort(key=lambda x:x['distinct_windows'],reverse=True)
    report=dict(window_trace_sha256=hashlib.sha256(raw).hexdigest(),records=records,
                unique_memory_windows=len(unique),actual_instruction_cache_differences=cache_differences,
                unmatched_windows=unmatched,windows_matching_multiple_source_offsets=ambiguous,
                candidate_images=selected,scope='Candidate code load identities from exact 64-byte original RAM windows',
                native_dispatch_installed=False,full_module_validation_required=True)
    a.report.parent.mkdir(parents=True,exist_ok=True)
    a.report.write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps({k:v for k,v in report.items() if k!='candidate_images'},indent=2))
    print('Candidate image/load pairs:',len(selected))


if __name__=='__main__':main()
