#!/usr/bin/env python3
"""Build the pinned Mednafen SH7095 CPU and test its host bus adapter."""
import argparse,hashlib,json,subprocess
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
REF=Path('/tmp/alpha-saturn-reference')
OUT=ROOT/'build/saturn_mednafen'
def main():
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('--test',action='store_true');a=p.parse_args()
 subprocess.run(['python3',str(ROOT/'tools/generate_saturn_mednafen.py')],check=True,stdout=subprocess.DEVNULL)
 inc=[REF/'include',ROOT/'src/saturn',ROOT/'third_party/SaturnRecomp/runner/include',ROOT/'third_party/mednafen-1.32.1/src/ss',OUT]
 common=['-O2','-ffunction-sections','-fdata-sections',*['-I'+str(i) for i in inc]]
 obj=OUT/'mednafen_cpu.o';log=OUT/'compile.log'
 cmd=['c++','-std=c++20','-Wno-deprecated-enum-enum-conversion',*common,'-c',str(ROOT/'src/saturn/mednafen_cpu.cpp'),'-o',str(obj)]
 run=subprocess.run(cmd,capture_output=True,text=True);log.write_text(run.stdout+run.stderr)
 if run.returncode:raise RuntimeError(log.read_text())
 print('Mednafen SH7095 CPU adapter compiled.',flush=True)
 if not a.test:return
 testobj=OUT/'cpu_test.o';subprocess.run(['cc','-std=gnu11',*common,'-include',str(ROOT/'src/saturn/sh2_native_registry.h'),'-c',str(ROOT/'tests/saturn_mednafen_cpu.c'),'-o',str(testobj)],check=True)
 bus=OUT/'bus_mednafen.o';subprocess.run(['cc','-std=gnu11','-DALPHA_SATURN_MEDNAFEN',*common,'-I'+str(ROOT/'third_party/SaturnRecomp/external/sh2-recomp-core/common'),'-I'+str(ROOT/'tools'),'-c',str(OUT/'bus_mednafen.c'),'-o',str(bus)],check=True)
 policy=OUT/'viewport.o';subprocess.run(['cc','-std=gnu11','-DALPHA_SATURN_MEDNAFEN',*common,'-c',str(ROOT/'src/saturn/viewport.c'),'-o',str(policy)],check=True)
 objects=[p for p in REF.glob('*.o') if p.name not in {'bios.o','sh2_interp.o','sh2_decoder.o','m68k.o','bus.o','viewport.o'}]+[bus,policy]
 objects+=sorted(Path('/tmp/alpha-saturn-sound/objects').glob('*.o'))
 exe=OUT/'cpu-check';subprocess.run(['c++',str(testobj),str(obj),*map(str,objects),'-Wl,--gc-sections','-L'+str(ROOT/'build/tools'),'-lalpha_chd','-Wl,-rpath,'+str(ROOT/'build/tools'),'-l:libsodium.so.23','-lm','-o',str(exe)],check=True)
 run=subprocess.run([str(exe)],capture_output=True,text=True);(ROOT/'evidence/saturn_mednafen_cpu.log').write_text(run.stdout+run.stderr)
 print(run.stdout+run.stderr,end='')
 if run.returncode:raise SystemExit(run.returncode)
 report=json.loads(next(l for l in run.stdout.splitlines() if l.startswith('{')))
 report.update(binary_sha256=hashlib.sha256(exe.read_bytes()).hexdigest(),scope='Behavioral CPU, endian bus, delay slot, external interrupt/RTE and separate-instance tests; not whole-game validation')
 (ROOT/'evidence/saturn_mednafen_cpu.json').write_text(json.dumps(report,indent=2)+'\n')
if __name__=='__main__':main()
