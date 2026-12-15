#!/usr/bin/env python3
"""Batch only observed immutable game-code callbacks into the next static compile."""
import argparse
import hashlib
import json
from pathlib import Path
import re

ROOT=Path(__file__).resolve().parents[1]

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--log',type=Path,required=True)
    p.add_argument('--report',type=Path,required=True)
    p.add_argument('--mutable-data',type=Path,help='Audited data-only exclusions within observed prefixes')
    p.add_argument('--section',choices=['main','aux','firmware'],default='main')
    p.add_argument('--stop-before-target',type=lambda s:int(s,0),help='Explicit code-phase boundary; exclude this and later observations')
    p.add_argument('--skip-resumable',action='store_true',help='Skip existing emitted resume labels as well as function entries')
    p.add_argument('--exclude-exception-returns',action='store_true',help='Exclude original-emulator IRQ resume points: native IRQ polls occur at emitted block boundaries')
    a=p.parse_args()
    image_relative,base,generated,source,seed_relative={
        'main':('upper/game_0_8c021000.bin',0x0c021000,'naomi','upper.cpp','upper/extra_entries.txt'),
        'aux':('upper/game_1_8dd80000.bin',0x0dd80000,'naomi_aux','aux.cpp','upper/extra_entries_aux.txt'),
        'firmware':('firmware/services.bin',0x0c018000,'naomi_firmware','firmware.cpp','firmware/extra_entries.txt'),
    }[a.section]
    image=ROOT/'cache/naomi'/image_relative
    data=image.read_bytes()
    mutable=[]
    if a.mutable_data:
        record=json.loads(a.mutable_data.read_text())
        if record['image_sha256']!=hashlib.sha256(data).hexdigest():raise ValueError('Mutable-data audit image differs')
        for region in record['regions']:
            lo,hi=int(region['start'],0)&0x1fffffff,int(region['end'],0)&0x1fffffff
            if not base<=lo<hi<=base+len(data):raise ValueError('Invalid audited data region')
            mutable.append((lo,hi))
    known=json.loads((ROOT/'cache/aot'/generated/'functions.json').read_text())
    compiled={int(f['entry'],0)&0x1fffffff for f in known['functions']}
    resumable=set()
    if a.skip_resumable:
        emitted=ROOT/'cache/aot'/generated/source
        resumable={int(x,16)&0x1fffffff for x in re.findall(r'case 0x([0-9a-f]{8})u: goto L_',emitted.read_text())}
    pattern=r'TRACE_TARGET from=([0-9a-f]{8}) target=([0-9a-f]{8}) bytes=([0-9a-f]{256})(?: kind=(\w+))?'
    accepted={};rejected=[];observed=0;already=0
    observations=list(re.finditer(pattern,a.log.read_text()))
    boundary=None
    if a.stop_before_target is not None:
        for index,m in enumerate(observations):
            if int(m[2],16)==a.stop_before_target:
                boundary=dict(target=hex(a.stop_before_target),from_pc=hex(int(m[1],16)),
                              excluded_observations=len(observations)-index,
                              prefix_sha256=hashlib.sha256(bytes.fromhex(m[3])).hexdigest())
                observations=observations[:index];break
        if boundary is None:raise ValueError('Requested phase boundary was not observed')
    for m in observations:
        if a.exclude_exception_returns and m[4]=='exception_return':continue
        site,target=int(m[1],16),int(m[2],16);physical=target&0x1fffffff
        if not base<=physical<base+len(data):continue
        observed+=1
        if physical in compiled or physical in resumable:already+=1;continue
        offset=physical-base;sample=bytes.fromhex(m[3])
        differences=[i for i,(x,y) in enumerate(zip(data[max(0,offset):max(0,offset)+len(sample)],sample)) if x!=y]
        in_data=lambda address:any(lo<=address<hi for lo,hi in mutable)
        if target&1 or offset<0 or offset+len(sample)>len(data) or in_data(physical) or any(not in_data(physical+i) for i in differences):
            rejected.append(dict(from_pc=hex(site),target=hex(target),reason='Observed code prefix is not the immutable supplied image'))
            continue
        canonical=physical if a.section=='firmware' else physical|0x80000000
        accepted[canonical]=dict(from_pc=hex(site),observed_target=hex(target),canonical_entry=hex(canonical),
            original_offset=hex(offset),bytes_verified=len(sample)-len(differences),sha256=hashlib.sha256(sample).hexdigest(),
            audited_mutable_bytes=[hex(physical+i) for i in differences])
    if not observed:raise ValueError('No original-code callback observations found')
    report=dict(log_sha256=hashlib.sha256(a.log.read_bytes()).hexdigest(),image_sha256=hashlib.sha256(data).hexdigest(),
        observed_unique_targets=observed,already_registered_entries=already,new_verified_targets=list(accepted.values()),rejected=rejected,
        pointer_sweep=False,mutable_data_audit=str(a.mutable_data) if a.mutable_data else None,
        skip_existing_resume_labels=a.skip_resumable,
        exclude_original_irq_resume_points=a.exclude_exception_returns,
        code_phase_boundary=boundary,
        scope='Observed reference-decoder path only; no unobserved pointer guessing or interpreter fallback in the native target.')
    a.report.write_text(json.dumps(report,indent=2)+'\n')
    if rejected:raise ValueError('Unverified new callbacks require classification; no seed file changed')
    seed_file=ROOT/'cache/naomi'/seed_relative;seeds=set(accepted)
    if seed_file.exists():
        seeds.update(int(s.split('#')[0].strip(),0) for s in seed_file.read_text().splitlines() if s.split('#')[0].strip())
    pending=seed_file.with_suffix('.pending.txt')
    pending.write_text('# Observed original-code callbacks; see retained per-section callback-target evidence.\n'+
                       ''.join(f'0x{x:08x}\n' for x in sorted(seeds)))
    pending.replace(seed_file)
    print(json.dumps(dict(observed=observed,already_registered_entries=already,new_verified=len(accepted),total_extra_seeds=len(seeds))))

if __name__=='__main__':main()
