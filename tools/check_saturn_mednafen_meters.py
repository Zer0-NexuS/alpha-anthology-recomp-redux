#!/usr/bin/env python3
"""Run original ISM constructors through Mednafen and the GPU capture path."""
import json,subprocess,tarfile,hashlib
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
ref=Path('/tmp/alpha-saturn-reference');work=ROOT/'build/saturn_meter_regression';work.mkdir(exist_ok=True)
inc=[ref/'include',ROOT/'src/saturn',ROOT/'third_party/SaturnRecomp/runner/include',ROOT/'third_party/SaturnRecomp/recompiler/include',ROOT/'tools']
flags=['-O2','-ffunction-sections','-fdata-sections','-DALPHA_SATURN_D3D11','-DALPHA_SATURN_MEDNAFEN',*['-I'+str(p) for p in inc]]
objects=[]
for source in [ROOT/'src/saturn/viewport.c',*[ROOT/'build/saturn_gpu_platform'/n for n in ['bus_gpu.c','vdp1_gpu.c','vdp2_geometry.c']]]:
 obj=work/(source.stem+'.o');subprocess.run(['cc','-std=gnu11',*flags,'-c',str(source),'-o',str(obj)],check=True);objects.append(obj)
objects+=[p for p in ref.glob('*.o') if p.name not in {'bios.o','sh2_interp.o','sh2_decoder.o','m68k.o','bus.o','vdp1.o','vdp2.o','debugview.o','png.o','viewport.o'}]
objects+=[ROOT/'build/saturn_mednafen/mednafen_cpu.o',*sorted(Path('/tmp/alpha-saturn-sound/objects').glob('*.o'))]
exe=work/'mednafen-meters'
subprocess.run(['c++','-std=c++20',*flags,str(ROOT/'tests/saturn_mednafen_meters.cpp'),str(ROOT/'src/saturn/gpu_canvas.cpp'),*map(str,objects),'-Wl,--gc-sections','-L'+str(ROOT/'build/tools'),'-lalpha_chd','-l:libsodium.so.23','-Wl,-rpath,'+str(ROOT/'build/tools'),'-o',str(exe)],check=True)
meta=json.loads((ROOT/'reference/saturn_v_ism_fixture.json').read_text());archive=ROOT/meta['archive']
if hashlib.sha256(archive.read_bytes()).hexdigest()!=meta['archive_sha256']:raise SystemExit('V-ISM graphics fixture archive changed')
with tarfile.open(archive) as tar:data=tar.extractfile(meta['member']).read()
if len(data)!=meta['bytes'] or hashlib.sha256(data).hexdigest()!=meta['sha256']:raise SystemExit('V-ISM graphics fixture changed')
vfixture=work/'v-ism-both.render';vfixture.write_bytes(data);cases=[];logs=[]
for fixture in [ROOT/'cache/saturn/zero3/render_fixtures/meter_layout.render.bin',vfixture]:
 run=subprocess.run([str(exe),str(fixture)],capture_output=True,text=True);logs.append(run.stdout+run.stderr);print(run.stdout+run.stderr,end='')
 if run.returncode:raise SystemExit(run.returncode)
 row=json.loads(run.stdout);row['fixture']=fixture.name;cases.append(row)
(ROOT/'evidence/saturn_mednafen_meter_regression.log').write_text('\n'.join(logs))
report=dict(passed=all(row['passed'] for row in cases),checks=sum(row['checks'] for row in cases),cases=cases,style_branches=[-1,0,1],retained_game_layouts_included=True,windows_gpu_execution=False)
(ROOT/'evidence/saturn_mednafen_meter_regression.json').write_text(json.dumps(report,indent=2)+'\n')
