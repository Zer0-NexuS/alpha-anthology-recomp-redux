#!/usr/bin/env python3
"""Append actual original CPU fetches while retaining all prior code versions."""
import argparse
import hashlib
import json
from pathlib import Path
import struct

ROOT=Path(__file__).resolve().parents[1]
def sha(data):return hashlib.sha256(data).hexdigest()
def key(line):
    core,pc,word,cycle=line.split()
    return int(core),int(pc,16)&0x07ffffff,int(word,16)
def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('prefix',type=Path,nargs='+',help='Actual-fetch prefixes, processed in their original order')
    p.add_argument('--report',type=Path,default=ROOT/'evidence/saturn_movement_trace_merge.json')
    p.add_argument('--scope',default='Original same-disc startup then both-player left/right, outward and inward walking; actual fetched code only')
    a=p.parse_args()
    trace=ROOT/'cache/oracle/saturn/zero3_code.trace';windows=trace.with_name('zero3_windows.bin')
    existing=trace.read_bytes();old_windows=windows.read_bytes()
    sound=ROOT/'cache/oracle/saturn/sound/actual_fetch.trace';old_sound=sound.read_bytes()
    if not old_windows.startswith(b'SWIN0001') or (len(old_windows)-8)%84:
        raise SystemExit('Invalid existing original code-window record stream')
    known={key(line) for line in existing.decode().splitlines()}
    sound_seen={tuple(line.split()[:2]) for line in old_sound.decode().splitlines()}
    added=[];append=[];sound_added=[];inputs=[]
    for prefix in a.prefix:
        incoming=Path(str(prefix)+'.code.trace').read_bytes()
        new_windows=Path(str(prefix)+'.windows.bin').read_bytes()
        new_sound=Path(str(prefix)+'.sound.trace').read_bytes()
        if not new_windows.startswith(b'SWIN0001') or (len(new_windows)-8)%84:
            raise SystemExit('Invalid original code-window record stream: '+str(prefix))
        new=set();before_sound=len(sound_added)
        for line in incoming.decode().splitlines():
            k=key(line)
            if k not in known:added.append(line);new.add(k);known.add(k)
        recorded=set()
        for at in range(8,len(new_windows),84):
            row=new_windows[at:at+84];core,pc,op,base,mismatch=struct.unpack_from('<5I',row)
            if core>1 or base!=((pc&0x07ffffff)&~63) or op>65535 or mismatch>1:
                raise SystemExit('Invalid actual-fetch window: '+str(prefix))
            k=core,pc&0x07ffffff,op
            if k in new and k not in recorded:append.append(row);recorded.add(k)
        if recorded!=new:
            raise SystemExit('An added actual code fetch lacks its original resident window: '+str(prefix))
        for line in new_sound.decode().splitlines():
            k=tuple(line.split()[:2])
            if k not in sound_seen:sound_added.append(line);sound_seen.add(k)
        inputs.append(dict(prefix=str(prefix),main_sha256=sha(incoming),windows_sha256=sha(new_windows),
            sound_sha256=sha(new_sound),added_main_versions=len(new),added_sound_versions=len(sound_added)-before_sound))
    combined=existing+(''.join(line+'\n' for line in added)).encode()
    combined_windows=old_windows+b''.join(append)
    combined_sound=old_sound+(''.join(line+'\n' for line in sound_added)).encode()
    trace.write_bytes(combined);windows.write_bytes(combined_windows);sound.write_bytes(combined_sound)
    report=dict(scope=a.scope,
        added_main_core_versions=len(added),added_resident_windows=len(append),added_sound_versions=len(sound_added),
        main_before_sha256=sha(existing),main_after_sha256=sha(combined),windows_after_sha256=sha(combined_windows),
        sound_before_sha256=sha(old_sound),sound_after_sha256=sha(combined_sound),
        inputs=inputs,input_prefixes=len(inputs),
        native_acceptance_pending=True)
    a.report.parent.mkdir(parents=True,exist_ok=True)
    a.report.write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
if __name__=='__main__':main()
