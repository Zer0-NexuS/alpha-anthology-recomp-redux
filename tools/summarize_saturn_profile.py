#!/usr/bin/env python3
"""Summarize GNU 64-bit little-endian gmon samples without call-graph expansion.

Format: the installed GNU libc sys/gmon_out.h. This uses time samples only;
noninstrumented translated functions do not have meaningful call-arc counts.
"""
import argparse
import array
import bisect
import collections
import hashlib
import json
from pathlib import Path
import struct
import subprocess
import sys

def summarize(exe,path):
    data=path.read_bytes()
    if data[:8]!=b'gmon\x01\x00\x00\x00':raise ValueError('Unsupported GNU profile version/endianness')
    symbols=[]
    for line in subprocess.check_output(['nm','-n','-S','--defined-only',str(exe)],text=True).splitlines():
        fields=line.split()
        if len(fields)==4 and fields[2] in ('t','T','w','W'):
            symbols.append((int(fields[0],16),int(fields[1],16),fields[3]))
    symbols.sort();addresses=[row[0] for row in symbols];ticks=collections.Counter();total=0;offset=20;rates=set()
    while offset<len(data):
        tag=data[offset];offset+=1
        if tag==1:offset+=20;continue
        if tag!=0:raise ValueError('Unsupported GNU profile record')
        low,high,bins,rate,dimension,abbreviation=struct.unpack_from('<QQII15sc',data,offset);offset+=40
        if high<=low or not bins or not rate or dimension.rstrip(b'\0')!=b'seconds':raise ValueError('Invalid time histogram')
        end=offset+bins*2
        if end>len(data):raise ValueError('Truncated time histogram')
        values=array.array('H');values.frombytes(data[offset:end]);offset=end
        if sys.byteorder!='little':values.byteswap()
        rates.add(rate)
        for i,count in enumerate(values):
            if not count:continue
            pc=low+((2*i+1)*(high-low))//(2*bins);n=bisect.bisect_right(addresses,pc)-1
            name='<alignment or external stub>'
            if n>=0 and pc<symbols[n][0]+symbols[n][1]:name=symbols[n][2]
            ticks[name]+=count;total+=count
    if len(rates)!=1 or not total:raise ValueError('No uniform nonempty time sample set')
    rate=rates.pop();groups=collections.Counter()
    for name,count in ticks.items():
        if name.startswith('alpha_i_'):group='compiled_main_instructions'
        elif name.startswith('alpha_sound_'):group='compiled_sound_instructions'
        elif name.startswith('alpha_native_lookup'):group='main_registry_lookup'
        else:group=name
        groups[group]+=count
    def rows(counter):return [dict(function=name,ticks=count,seconds=count/rate,percent=100*count/total) for name,count in counter.most_common()]
    return dict(binary_sha256=hashlib.sha256(exe.read_bytes()).hexdigest(),gmon_sha256=hashlib.sha256(data).hexdigest(),
        sample_rate=rate,sampled_cpu_seconds=total/rate,total_ticks=total,functions=rows(ticks)[:40],groups=rows(groups),
        scope='Statistical CPU-time samples for this native diagnostic sequence; not Windows FPS or complete game acceptance')

def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('exe',type=Path);p.add_argument('gmon',type=Path);p.add_argument('--output',type=Path)
    a=p.parse_args();report=summarize(a.exe,a.gmon);text=json.dumps(report,indent=2)+'\n'
    if a.output:a.output.write_text(text)
    else:print(text,end='')

if __name__=='__main__':main()
