"""Run only a successfully built/current Hyper core and bind actual inputs."""
import argparse,hashlib,json,subprocess,sys
from pathlib import Path
from verified_module import ROOT
from build_cache_guard import verify_link,file_records,verify_files

def main():
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('--output',type=Path,required=True);a=p.parse_args()
 exe=ROOT/'build/collection_review_native/hyper_native183';out=a.output.resolve();out.mkdir(parents=True,exist_ok=True)
 recipe=verify_link(exe);runtime=ROOT/'build/runtime/hyper';assert(runtime/'program.bin').is_file(),'Stage checked Hyper runtime first'
 inputs=[p for p in runtime.rglob('*')if p.is_file()]+[ROOT/'cache/tests'/n for n in ['hyper_scalar_vectors183.bin','hyper_extra_source_vectors183.bin','hyper_extended_vectors183.bin','hyper_palette_vectors183.bin']]+[ROOT/'tests/hyper_reference_inputs/21.txt']
 before=file_records(inputs);command=[str(exe),str(ROOT),str(out)]
 proof={'command':command,'executable_sha256':recipe['artifact_sha256'],'executable_bytes':exe.stat().st_size,'objects':recipe['objects'],'link_receipt_verified':True,'link_receipt_sha256':hashlib.sha256(exe.with_suffix('.build.json').read_bytes()).hexdigest(),'runtime_inputs':before,'review_script_sha256':hashlib.sha256(Path(__file__).read_bytes()).hexdigest(),'private_diagnostic':True,'Windows_runtime':False}
 print(json.dumps({k:v for k,v in proof.items()if k not in ['runtime_inputs','command']}),flush=True)
 with(out/'Verification.log').open('w')as f:r=subprocess.run(command,stdout=f,stderr=subprocess.STDOUT,cwd=ROOT)
 proof.update(returncode=r.returncode,runtime_inputs_unchanged=verify_files(before),passed=r.returncode==0 and verify_files(before));(out/'Verification.json').write_text(json.dumps(proof,indent=2)+'\n');print((out/'Verification.log').read_text()[-9000:]);sys.exit(0 if proof['passed']else 1)
if __name__=='__main__':main()
