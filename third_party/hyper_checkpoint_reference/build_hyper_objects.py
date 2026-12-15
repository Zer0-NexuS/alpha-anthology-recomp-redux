from pathlib import Path
from concurrent.futures import ThreadPoolExecutor
import subprocess, json, hashlib, time

ROOT=Path(__file__).resolve().parent
SOURCE=ROOT/'native_upper_rebuild/aot/hyper_generated'
OUT=ROOT/'build';OUT.mkdir(exist_ok=True)
FILES=sorted(SOURCE.glob('upper_*.cpp'))
assert len(FILES)==60
FLAGS=['-m68000','-Os','-std=c++17','-ffreestanding','-fno-exceptions',
       '-fno-rtti','-fno-stack-protector','-fno-pie',
       '-fno-asynchronous-unwind-tables','-fno-unwind-tables',
       '-fno-strict-aliasing','-ffunction-sections','-fdata-sections',
       '-I',str(ROOT/'native_upper_rebuild/aot')]
def build(src):
    obj=OUT/(src.stem+'.o')
    start=time.monotonic()
    p=subprocess.run(['m68k-linux-gnu-g++',*FLAGS,'-c',str(src),'-o',str(obj)],capture_output=True,text=True)
    if p.returncode:raise RuntimeError(src.name+': '+p.stderr[-1000:])
    return {'name':src.name,'bytes':obj.stat().st_size,'sha256':hashlib.file_digest(obj.open('rb'),'sha256').hexdigest(),'seconds':round(time.monotonic()-start,2)}
with ThreadPoolExecutor(max_workers=4) as pool:
    results=[]
    for item in pool.map(build,FILES):
        print(item['name'],item['bytes'],flush=True)
        results.append(item)
(OUT/'objects_manifest.json').write_text(json.dumps({'status':'HYPER_GAME_MODULE_M68K_OBJECTS_UNLINKED','module':'X_0544.dec','units':results},indent=2)+'\n')
