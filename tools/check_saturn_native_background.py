"""Native-scale visual contract plus source/embedded-shader binding checks."""
import hashlib,json,re,subprocess
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
def main():
 work=ROOT/'build/saturn20/contract';work.mkdir(parents=True,exist_ok=True)
 source=ROOT/'src/saturn/shaders/vdp2.hlsl';text=source.read_text()
 from generate_saturn_d3d_shaders import adapt
 assert adapt('vdp2')[0]==text,'Shader regeneration would restore old layout'
 kernel=text[text.index('bool2 equal'):]
 kernel=re.sub(r'\b(?:inout|out)\s+(bool|uint|int|float3)\s+(\w+)',r'\1& \2',kernel)
 kernel=re.sub(r'\[numthreads\([^\]]+\)\]','',kernel).replace('[loop]','')
 kernel=kernel.replace('void main(uint3 gl_GlobalInvocationID : SV_DispatchThreadID)','void hlsl_compose(uint3 gl_GlobalInvocationID)').replace('int2(gl_GlobalInvocationID.xy)','int2(int(gl_GlobalInvocationID.r),int(gl_GlobalInvocationID.g))')
 (work/'composition_kernel.inc').write_text(kernel)
 includes=[Path('/tmp/alpha-saturn-reference/include'),ROOT/'tests',ROOT/'src/saturn',ROOT/'third_party/SaturnRecomp/runner/include',ROOT/'third_party/SaturnRecomp/recompiler/include',work]
 exe=work/'native-background'
 subprocess.run(['c++','-std=c++20','-O2',*['-I'+str(p)for p in includes],str(ROOT/'tests/saturn_native_background.cpp'),'-o',str(exe)],check=True)
 run=subprocess.run([str(exe)],capture_output=True,text=True);(work/'check.log').write_text(run.stdout+run.stderr)
 if run.returncode:raise RuntimeError(run.stdout+run.stderr)
 report=json.loads(run.stdout);report['sources']={str(p.relative_to(ROOT)):hashlib.sha256(p.read_bytes()).hexdigest()for p in [source,ROOT/'tools/generate_saturn_d3d_shaders.py',ROOT/'tests/saturn_native_background.cpp',ROOT/'src/saturn/background_profiles.h',ROOT/'src/saturn/shaders/background_travel.hlsli',ROOT/'src/saturn/scene_layout.h']}
 out=ROOT/'evidence/saturn20';out.mkdir(parents=True,exist_ok=True);(out/'Native_Background_Contract.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
if __name__=='__main__':main()
