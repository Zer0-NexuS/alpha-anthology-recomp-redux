#!/usr/bin/env python3
"""Draw developer references using production command placement, never a player renderer."""
import argparse,re,subprocess,hashlib,json
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
def restore_stage_tags(captures):
 # Old graphics-only stage fixtures deliberately erased work RAM, including
 # the resident module. Recreate its identity only from the original disc
 # observations bound to these exact graphics inputs, never the fighter ID.
 measured=json.loads((ROOT/'reference/saturn_background_layer_measurements.json').read_text())['cases']
 routes={r['route']:r for r in json.loads((ROOT/'reference/saturn_background_travel.json').read_text())['routes']}
 index={str((ROOT/path).with_suffix('').resolve()):(row,digest)for row in measured for path,digest in row['captures'].items()}
 from generate_saturn_background_travel import fingerprint
 for capture in captures:
  item=index.get(str(capture.resolve()))
  if not item:continue
  row,digest=item;data=Path(str(capture)+'.v2');module=ROOT/f'cache/saturn/zero3/STG{row["observed_stage_module"]:02X}.Z'
  if hashlib.sha256(data.read_bytes()).hexdigest()!=digest:raise ValueError('Original stage graphics input changed: '+str(data))
  raw=module.read_bytes()
  if hashlib.sha256(raw).hexdigest()!=routes[row['name']]['original_module_sha256']:raise ValueError('Original stage module changed: '+str(module))
  tag=Path(str(capture)+'.stage-id');temporary=Path(str(tag)+'.partial');temporary.write_text(f'{fingerprint(raw[:64]):08x}\n');temporary.replace(tag)
def main():
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('captures',type=Path,nargs='+');p.add_argument('--suffix',default='.native');p.add_argument('--command-source',type=Path,default=ROOT/'src/saturn/gpu_canvas.cpp',help='Optional retained production source for before/after reference comparisons');a=p.parse_args()
 restore_stage_tags(a.captures)
 work=ROOT/'build/saturn_native_scene';work.mkdir(exist_ok=True)
 text=(ROOT/'src/saturn/shaders/vdp2.hlsl').read_text();text=text[text.index('bool2 equal'):];text=re.sub(r'\b(?:inout|out)\s+(bool|uint|int|float3)\s+(\w+)',r'\1& \2',text);text=re.sub(r'\[numthreads\([^\]]+\)\]','',text);text=text.replace('[loop]','');text=text.replace('void main(uint3 gl_GlobalInvocationID : SV_DispatchThreadID)','void hlsl_compose(uint3 gl_GlobalInvocationID)').replace('int2(gl_GlobalInvocationID.xy)','int2(int(gl_GlobalInvocationID.r),int(gl_GlobalInvocationID.g))');(work/'composition_kernel.inc').write_text(text)
 ref=Path('/tmp/alpha-saturn-reference');inc=[ref/'include',ROOT/'src/saturn',ROOT/'third_party/SaturnRecomp/runner/include',ROOT/'third_party/SaturnRecomp/recompiler/include',work];flags=['-I'+str(i) for i in inc]
 obj=work/'raster.o';subprocess.run(['cc','-std=gnu11','-O2','-ffunction-sections','-fdata-sections',*flags,'-c',str(ROOT/'src/saturn/canvas_raster.c'),'-o',str(obj)],check=True)
 exe=work/'replay';subprocess.run(['c++','-std=c++20','-O2','-ffunction-sections','-fdata-sections',*flags,str(ROOT/'tests/saturn_scene_native_replay.cpp'),str(a.command_source),str(obj),*map(str,ref.glob('*.o')),'-Wl,--gc-sections','-L'+str(ROOT/'build/tools'),'-lalpha_chd','-l:libsodium.so.23','-Wl,-rpath,'+str(ROOT/'build/tools'),'-o',str(exe)],check=True)
 subprocess.run([str(exe),a.suffix,*map(str,a.captures)],check=True)
if __name__=='__main__':main()
