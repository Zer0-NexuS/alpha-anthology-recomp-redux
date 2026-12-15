#!/usr/bin/env python3
"""Compare static sound instructions with the separate original 68000 core."""
import hashlib
import importlib.util
import json
from pathlib import Path
import struct
import subprocess

ROOT=Path(__file__).resolve().parents[1]
OUT=Path('/tmp/alpha-saturn-sound/check')

def main():
    OUT.mkdir(exist_ok=True);ram=bytearray(0x4000);struct.pack_into('>II',ram,0,0x800,0x100)
    struct.pack_into('>I',ram,27*4,0x1a0);struct.pack_into('>H',ram,0x1b0,0xff55)
    pc=0x100;entries=[]
    def emit(hexbytes):
        nonlocal pc
        data=bytes.fromhex(hexbytes);entries.append(pc);ram[pc:pc+len(data)]=data;pc+=len(data)
    for code in ['203c12345678','207c00000400','323cffff','5241','20c0','5218',
                 '2f00','4280','241f','48e7c0c0','4cdf0303']:
        emit(code)
    emit('363a'+struct.pack('>h',0x1b0-(pc+2)).hex())
    emit('4eb900000180');emit('4e722000');emit('60fe')
    for addr,data,pcs in [(0x180,'70074e75',[0x180,0x182]),(0x1a0,'52834e73',[0x1a0,0x1a2])]:
        blob=bytes.fromhex(data);ram[addr:addr+len(blob)]=blob;entries.extend(pcs)
    # Exact PC-relative command vector reported by the current Windows log.
    ram[0x1aee:0x1af2]=bytes.fromhex('4efa07f6');entries.append(0x1aee)
    image=OUT/'program.bin';image.write_bytes(ram)
    spec=importlib.util.spec_from_file_location('alpha_test_sound_decoder',ROOT/'third_party/cps2recomp/tools/m68k.py')
    decoder=importlib.util.module_from_spec(spec);spec.loader.exec_module(decoder)
    rows=[]
    for addr in entries:
        ins=decoder.decode(ram,addr)
        if ins.text=='?':raise ValueError('Unknown fixture instruction')
        rows.append(dict(pc=addr,bytes=ram[addr:addr+ins.length].hex(),length=ins.length))
    ir=OUT/'test_ir.jsonl';ir.write_text(''.join(json.dumps(r)+'\n' for r in rows));gen=OUT/'generated'
    subprocess.run(['python3',str(ROOT/'tools/emit_saturn_sound.py'),'--ir',str(ir),'--output',str(gen)],check=True,capture_output=True)
    flags=['cc','-std=gnu11','-O2','-I'+str(gen),'-I'+str(ROOT/'third_party/SaturnRecomp/runner/include'),'-I'+str(ROOT/'src/saturn')]
    harness=ROOT/'tests/saturn_sound_aot.c';source=ROOT/'third_party/SaturnRecomp/runner/src/m68k.c'
    subprocess.run(flags+['-DALPHA_NATIVE_SOUND',str(harness),str(OUT.parent/'native_sound_core.c'),
        *map(str,gen.glob('sound_*.c')),str(gen/'registry.c'),'-o',str(OUT/'native')],check=True)
    subprocess.run(flags+[str(harness),str(source),'-o',str(OUT/'reference')],check=True)
    results={}
    for mode in ['native','reference']:
        result=subprocess.run([str(OUT/mode),str(image),str(OUT/(mode+'.bin'))],capture_output=True,text=True)
        (OUT/(mode+'.log')).write_text(result.stdout+result.stderr)
        if result.returncode:raise SystemExit(mode+' sound verification failed: '+result.stdout+result.stderr)
        results[mode]=json.loads(result.stdout.strip())
    a=(OUT/'native.bin').read_bytes();b=(OUT/'reference.bin').read_bytes()
    if a!=b:raise SystemExit('Native/reference sound snapshots differ')
    symbols=subprocess.run(['nm',str(OUT/'native')],capture_output=True,text=True,check=True).stdout
    if any(name in symbols.split() for name in ['step','alpha_sound_semantics','fetch16','fetch32']):
        raise SystemExit('Unspecialized sound executor/fetch helper was linked')
    report=dict(passed=True,results=results,identical_bytes=len(a),snapshot_sha256=hashlib.sha256(a).hexdigest(),
        scope='Instruction/immediate/EA behavior, RMW postincrement, stack and MOVEM, PC-relative data, JSR/RTS, STOP/IRQ/RTE, strict unknown-version stop',
        runtime_decoder_linked=False,real_platform_sound_verified=False)
    (ROOT/'evidence/saturn_sound_aot_check.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))

if __name__=='__main__':main()
