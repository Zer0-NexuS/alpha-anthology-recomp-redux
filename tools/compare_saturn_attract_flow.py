#!/usr/bin/env python3
"""Compare fresh no-input static execution with the independent ISA trace.

These checks cover CPU/game control flow, audio and captured graphics commands.
They do not execute GPU kernels or establish visual/performance acceptance.
"""
import hashlib
import json
from pathlib import Path

ROOT=Path(__file__).resolve().parents[1]

def main():
    reports={}
    traces={}
    for name,prefix in [('native','gpu'),('reference','reference_gpu')]:
        reports[name]=json.loads((ROOT/f'evidence/saturn_{prefix}_neutral_stream.json').read_text())
        traces[name]=(ROOT/f'evidence/saturn_{prefix}_neutral_flow.trace').read_bytes()
    native,reference=reports['native'],reports['reference']
    keys=['fields','cycles','presentations','submissions','source_commands',
          'max_commands_per_submission','material_upload_bytes',
          'guest_readback_requests','audio_frames','audio_sha256','state_sha256']
    differences={k:dict(native=native[k],reference=reference[k])
                 for k in keys if native[k]!=reference[k]}
    a,b=traces['native'].splitlines(),traces['reference'].splitlines()
    first=next((i+1 for i,(x,y) in enumerate(zip(a,b)) if x!=y),None)
    if first is None and len(a)!=len(b):first=min(len(a),len(b))+1
    passed=(native['passed'] and reference['passed'] and native['fields']>=3600
            and native['presentations']>=3000 and native['source_commands']>100000
            and not differences and first is None)
    result=dict(passed=passed,fields=native['fields'],compared_checkpoints=min(len(a),len(b)),
                identical_checkpoints=sum(x==y for x,y in zip(a,b)),
                first_different_checkpoint=first,different_report_fields=differences,
                trace_sha256={k:hashlib.sha256(v).hexdigest() for k,v in traces.items()},
                fresh_start=True,controller_input='None',original_isa_reference=True,
                gpu_kernels_executed=False,visual_acceptance=False,
                windows_performance_acceptance=False,full_game_acceptance=False)
    (ROOT/'evidence/saturn_attract_native_reference.json').write_text(json.dumps(result,indent=2)+'\n')
    print(json.dumps(result,indent=2))
    if not passed:raise SystemExit('Attract native/reference comparison failed')

if __name__=='__main__':main()
