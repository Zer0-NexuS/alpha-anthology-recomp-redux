#!/usr/bin/env python3
"""List original VDP1 commands in a retained graphics-only frame."""
import argparse,subprocess
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser(description=__doc__);p.add_argument('capture',type=Path);p.add_argument('--output',type=Path);a=p.parse_args();ref=Path('/tmp/alpha-saturn-reference');work=ROOT/'build/saturn_graphics_inspection';work.mkdir(exist_ok=True);exe=work/'draws'
flags=['-I'+str(x) for x in [ref/'include',ROOT/'src/saturn',ROOT/'third_party/SaturnRecomp/runner/include',ROOT/'third_party/SaturnRecomp/recompiler/include']]
subprocess.run(['cc','-std=gnu11','-O2',*flags,str(ROOT/'tools/saturn_dump_draws.c'),*map(str,ref.glob('*.o')),'-Wl,--gc-sections','-L'+str(ROOT/'build/tools'),'-lalpha_chd','-Wl,-rpath,'+str(ROOT/'build/tools'),'-lm','-o',str(exe)],check=True)
r=subprocess.run([str(exe),str(a.capture)],check=True,capture_output=True,text=True)
if a.output:a.output.write_text(r.stdout)
else:print(r.stdout,end='')
