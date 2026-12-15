"""Bind fresh default-grid native movies to the current build and real audio inputs."""
import argparse,hashlib,json,subprocess,sys
from pathlib import Path
from verified_module import ROOT
from build_cache_guard import verify_link,file_records,verify_files

def main():
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('--output',type=Path,required=True);p.add_argument('--hero',type=int);a=p.parse_args()
 exe=ROOT/'build/collection_review_native/hyper_default_grid183';receipt=verify_link(exe);out=a.output.resolve();out.mkdir(parents=True,exist_ok=False)
 runtime=ROOT/'build/runtime/hyper';inputs=[x for x in runtime.rglob('*')if x.is_file()]+list((ROOT/'tests/hyper_reference_inputs').glob('*.txt'))
 before=file_records(inputs);command=[str(exe),str(ROOT),str(out)]+([str(a.hero)]if a.hero is not None else [])
 proof={'command':command,'artifact_sha256':receipt['artifact_sha256'],'artifact_bytes':exe.stat().st_size,'link_receipt_verified_before_run':True,'runtime_and_movies':before,'review_script_sha256':hashlib.sha256(Path(__file__).read_bytes()).hexdigest(),'private_native':True,'Windows_runtime':False,'production_audio':True,'game_RAM_assists':False,'state_resume':False,'hidden_Start_variants_covered':False}
 with(out/'Verification.log').open('w')as f:run=subprocess.run(command,cwd=ROOT,stdout=f,stderr=subprocess.STDOUT)
 unchanged=verify_files(before);proof.update(returncode=run.returncode,inputs_unchanged=unchanged,passed=run.returncode==0 and unchanged);(out/'Verification.json').write_text(json.dumps(proof,indent=2)+'\n');print((out/'Verification.log').read_text()[-6500:]);sys.exit(0 if proof['passed']else 1)
if __name__=='__main__':main()
