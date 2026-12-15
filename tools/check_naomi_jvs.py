#!/usr/bin/env python3
"""Compare native MIE replies with the retained original-emulator packet stream."""
from pathlib import Path
import hashlib,json,subprocess,zlib
from build_naomi_check import ROOT,RUNTIME,objects,run

def main():
    work=Path('/tmp/alpha-naomi-build/jvs');work.mkdir(parents=True,exist_ok=True)
    record=json.loads((ROOT/'evidence/naomi_original_jvs_trace.json').read_text())
    packed=(ROOT/'cache/oracle/naomi/jvs/original_packets.bin.zlib').read_bytes()
    if hashlib.sha256(packed).hexdigest()!=record['packed_sha256']:raise ValueError('Original packet archive differs')
    raw=zlib.decompress(packed)
    if hashlib.sha256(raw).hexdigest()!=record['sha256']:raise ValueError('Original packet fixture differs')
    fixture=work/'original_packets.bin';fixture.write_bytes(raw)
    obj=objects('g++',[ROOT/'tests/naomi_jvs_replay.cpp'],[RUNTIME/'include',ROOT/'src/naomi'],work/'objects',[])
    executable=work/'replay';run(['g++',*obj,'-o',executable],work/'link.log')
    result=subprocess.run([executable,fixture],capture_output=True,text=True)
    report=dict(passed=result.returncode==0,exit=result.returncode,output=result.stdout+result.stderr,
        original_packets=record['packets'],fixture_sha256=record['sha256'],
        scope='Captured original BIOS/startup/attract I/O traffic only; not interactive gameplay acceptance.')
    (ROOT/'evidence/naomi_jvs_replay.json').write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps(report,indent=2));raise SystemExit(result.returncode)
if __name__=='__main__':main()
