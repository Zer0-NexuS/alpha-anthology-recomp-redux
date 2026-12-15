from pathlib import Path
from concurrent.futures import ThreadPoolExecutor
import subprocess

R=Path(__file__).resolve().parent
A=R/'native_upper_rebuild/aot'
OUT=R/'build'
sources=sorted(p for p in (A/'hyper_generated').glob('upper_*.cpp') if int(p.stem[6:])>=100)
assert len(sources)==8
flags=['-m68000','-Os','-std=c++17','-ffreestanding','-fno-exceptions','-fno-rtti',
       '-fno-stack-protector','-fno-pie','-fno-asynchronous-unwind-tables',
       '-fno-unwind-tables','-fno-strict-aliasing','-ffunction-sections',
       '-fdata-sections','-I',str(A)]
def compile(source):
    out=OUT/(source.stem+'.o')
    p=subprocess.run(['m68k-linux-gnu-g++',*flags,'-c',str(source),'-o',str(out)],capture_output=True,text=True)
    if p.returncode:raise RuntimeError(source.name+': '+p.stderr[-1200:])
    return source.name,out.stat().st_size
with ThreadPoolExecutor(max_workers=4) as pool:
    for item in pool.map(compile,sources):print(*item,flush=True)
