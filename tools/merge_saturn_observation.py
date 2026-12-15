#!/usr/bin/env python3
"""Retain original fetched code versions from one completed reference run."""
import argparse
import hashlib
import json
from pathlib import Path
import struct

ROOT=Path(__file__).resolve().parents[1]

def digest(path):return hashlib.sha256(path.read_bytes()).hexdigest()

def merge_lines(target,source,key):
    old=target.read_text().splitlines();seen={key(line) for line in old};added=0
    for line in source.read_text().splitlines():
        k=key(line)
        if k not in seen:old.append(line);seen.add(k);added+=1
    target.write_text('\n'.join(old)+'\n')
    return dict(path=str(target.relative_to(ROOT)),records=len(old),added=added,sha256=digest(target),source_sha256=digest(source))

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('prefix',type=Path)
    a=p.parse_args();prefix=str(a.prefix)
    def main_key(line):
        core,pc,op,cycle=line.split()
        return int(core),int(pc,16)&0x07ffffff,int(op,16)
    def sound_key(line):
        pc,data,cycle=line.split();return int(pc,16),bytes.fromhex(data)
    report={}
    report['main']=merge_lines(ROOT/'cache/oracle/saturn/zero3_code.trace',Path(prefix+'.code.trace'),main_key)
    target=ROOT/'cache/oracle/saturn/zero3_windows.bin';source=Path(prefix+'.windows.bin')
    previous=target.read_bytes();incoming=source.read_bytes()
    for data in [previous,incoming]:
        if data[:8]!=b'SWIN0001' or (len(data)-8)%84:raise ValueError('Incomplete original code windows')
    records=[previous[i:i+84] for i in range(8,len(previous),84)];seen=set(records);added=0
    for i in range(8,len(incoming),84):
        record=incoming[i:i+84]
        core,pc,op,base,diff=struct.unpack('<5I',record[:20])
        if core>1 or op>65535 or base!=((pc&0x07ffffff)&~63) or diff>1:raise ValueError('Invalid original window')
        if record not in seen:records.append(record);seen.add(record);added+=1
    target.write_bytes(b'SWIN0001'+b''.join(records))
    report['windows']=dict(path=str(target.relative_to(ROOT)),records=len(records),added=added,sha256=digest(target),source_sha256=digest(source))
    report['sound']=merge_lines(ROOT/'cache/oracle/saturn/sound/actual_fetch.trace',Path(prefix+'.sound.trace'),sound_key)
    report['scope']='Original startup, player-two join, Ryu/Ken two-player battle and scripted movement/attacks'
    (ROOT/'evidence/saturn_two_player_trace_merge.json').write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps(report,indent=2))

if __name__=='__main__':main()
