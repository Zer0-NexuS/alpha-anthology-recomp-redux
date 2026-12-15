#!/usr/bin/env python3
"""Compare matched bounded native/decoder stops; this is not a hardware-emulator oracle."""
import argparse
import hashlib
import json
from pathlib import Path
import re
import struct

ROOT=Path(__file__).resolve().parents[1]

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--native',type=Path,required=True)
    p.add_argument('--reference',type=Path,required=True)
    p.add_argument('--native-log',type=Path,required=True)
    p.add_argument('--reference-log',type=Path,required=True)
    p.add_argument('--output',type=Path,required=True)
    p.add_argument('--verify-bios-service-copies',action='store_true')
    boundary=p.add_mutually_exclusive_group()
    boundary.add_argument('--target',type=lambda s:int(s,0),help='Match an explicit untranslated native target/reference boundary')
    boundary.add_argument('--cycle-budget',type=int,help='Require matched PC at bounded cycle-budget stops')
    a=p.parse_args()
    if a.cycle_budget is not None:
        pattern=r'STOP reason=cycle budget reached pc=([0-9a-f]+) cycles=(\d+)'
        stops=[re.search(pattern,x.read_text()) for x in [a.native_log,a.reference_log]]
        if not all(stops) or stops[0][1]!=stops[1][1] or any(
            not a.cycle_budget<=int(s[2])<a.cycle_budget+4096 for s in stops):
            raise ValueError('Budget stops must have identical PCs and bounded overshoot')
        stop=dict(kind='cycle budget',budget=a.cycle_budget,pc='0x'+stops[0][1],
                  native_cycles=int(stops[0][2]),reference_cycles=int(stops[1][2]))
    elif a.target is not None:
        if f'UNTRANSLATED target={a.target:08x}' not in a.native_log.read_text() or \
           f'STOP reason=reference target boundary pc={a.target:08x}' not in a.reference_log.read_text():
            raise ValueError('The explicit native target/reference boundary differs')
        stop=dict(kind='untranslated native target',target=hex(a.target))
    else:
        pattern=r'UNMAPPED address=([0-9a-f]+) size=(\d+) write=(\d+)'
        stops=[re.search(pattern,x.read_text()) for x in [a.native_log,a.reference_log]]
        if not all(stops) or stops[0].groups()!=stops[1].groups():
            raise ValueError('Both runs must stop at the same strict hardware access')
        stop=dict(address='0x'+stops[0][1],bytes=int(stops[0][2]),write=bool(int(stops[0][3])))
    counts=re.findall(r'\binterpreted=(\d+)\b',a.native_log.read_text())
    if not counts or any(int(count) for count in counts):
        raise ValueError('Native execution used an interpreter or did not report its count')
    report=dict(scope='AOT vs separate decoder of the supplied original code, with the same measured BIOS-data fixture; not complete original-emulator or hardware parity.',
                stop=stop,
                native_interpreted_instructions=0,memories={})
    for suffix,size in [('ram',32<<20),('vram',16<<20),('aram',8<<20)]:
        x=Path(str(a.native)+'.'+suffix).read_bytes();y=Path(str(a.reference)+'.'+suffix).read_bytes()
        if len(x)!=size or len(y)!=size or x!=y:raise ValueError('Memory differs: '+suffix)
        report['memories'][suffix]=dict(bytes=size,equal=True,sha256=hashlib.sha256(x).hexdigest())
    x=struct.unpack('<74I',Path(str(a.native)+'.context').read_bytes())
    y=struct.unpack('<74I',Path(str(a.reference)+'.context').read_bytes())
    if any(v!=w for i,(v,w) in enumerate(zip(x,y)) if i!=24 and i<70):
        raise ValueError('Architectural registers differ')
    report['context']=dict(architectural_registers_equal=True,
        excluded={'24':'Native block/call PC sampling versus decoder instruction PC','70-73':'Cycle/deadline estimates'},
        differences=[dict(word=i,native=hex(v),reference=hex(w)) for i,(v,w) in enumerate(zip(x,y)) if v!=w])
    dma=[Path(str(prefix)+'.dma') for prefix in [a.native,a.reference]]
    if any(p.exists() for p in dma):
        if not all(p.exists() for p in dma):raise ValueError('Paired DMA snapshots required')
        x,y=[p.read_bytes() for p in dma]
        if x!=y or len(x)!=360 or struct.unpack_from('<I',x)[0]!=0x444d4131:
            raise ValueError('DMA register/configuration snapshots differ')
        report['dma_state']=dict(bytes=len(x),equal=True,sha256=hashlib.sha256(x).hexdigest(),
            includes='All 64 G2 words, 7 PVR-DMA words, 17 SH-4 DMAC words and disabled-trigger write count; no timing deadlines')
    storage=[Path(str(prefix)+'.g1') for prefix in [a.native,a.reference]]
    if any(p.exists() for p in storage):
        if not all(p.exists() for p in storage):raise ValueError('Paired G1 snapshots required')
        x,y=[p.read_bytes() for p in storage]
        if x!=y or len(x)!=92 or struct.unpack_from('<I',x)[0]!=0x47315331:
            raise ValueError('G1 cartridge/DMA snapshots differ')
        report['g1_state']=dict(bytes=len(x),equal=True,sha256=hashlib.sha256(x).hexdigest(),
            includes='G1 configuration/progress, cartridge PIO/DMA offsets and transfer/read counters; no timing deadlines')
    sound=[Path(str(prefix)+'.aica') for prefix in [a.native,a.reference]]
    if any(path.exists() for path in sound):
        if not all(path.exists() for path in sound):raise ValueError('Paired AICA snapshots required')
        x,y=[path.read_bytes() for path in sound]
        if x!=y or len(x)<0x8000*4 or struct.unpack_from('<I',x)[0]!=0x41494331:
            raise ValueError('AICA execution state differs')
        report['aica_state']=dict(bytes=len(x),equal=True,sha256=hashlib.sha256(x).hexdigest(),
            includes='Registers, ARM execution state, timer phase, 64 channels, DSP; ARAM compared separately; scheduler phase excluded')
    if a.verify_bios_service_copies:
        ram=Path(str(a.native)+'.ram').read_bytes();copies=[]
        image=(ROOT/'cache/naomi/upper/game_0_8c021000.bin').read_bytes()
        for source,literal,size in [('service_data_0c01f100.bin',0x8c109310,20),('service_data_0c01f000.bin',0x8c109314,68)]:
            # Destinations come from the original caller's literal operands,
            # not the service-table pointer variable next to the first buffer.
            address=struct.unpack_from('<I',image,literal-0x8c021000)[0]
            target=address&0x01ffffff
            data=(ROOT/'cache/naomi/firmware'/source).read_bytes()
            if len(data)!=size or ram[target:target+size]!=data:
                raise ValueError('Original firmware service copy differs: '+source)
            copies.append(dict(destination=hex(address),original_literal=hex(literal),bytes=size,sha256=hashlib.sha256(data).hexdigest()))
        report['original_firmware_copies']=copies
    clocks=[Path(str(prefix)+'.rtc') for prefix in [a.native,a.reference]]
    if any(path.exists() for path in clocks):
        if not all(path.exists() for path in clocks):raise ValueError('Paired RTC snapshots required')
        x,y=[struct.unpack('<4I',path.read_bytes()) for path in clocks]
        if x[:3]!=y[:3] or x[0]!=0x52544331:raise ValueError('RTC counter/write gate differs')
        report['rtc_state']=dict(counter=x[1],write_enable=x[2],equal=True,
            native_cycles_to_tick=x[3],reference_cycles_to_tick=y[3],
            phase_excluded='SH4 cycle estimates differ; original BIOS scheduler phase was not captured')
    a.output.parent.mkdir(parents=True,exist_ok=True)
    a.output.write_text(json.dumps(report,indent=2)+'\n')
    print('PASS: matched strict stop, architectural registers and all 56 MiB of memory'+
          ('; both original firmware service payload copies verified.' if a.verify_bios_service_copies else '.'))

if __name__=='__main__':main()
