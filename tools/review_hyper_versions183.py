"""Run own source-derived Hyper version selections with exact fresh input replay."""
import argparse,hashlib,json,subprocess,sys
from pathlib import Path
from verified_module import ROOT
from build_cache_guard import verify_link,file_records,verify_files

def main():
 p=argparse.ArgumentParser(description=__doc__)
 p.add_argument('--output',type=Path,required=True)
 p.add_argument('--suite',choices=['normal','Start','all'],default='all')
 p.add_argument('--case',help='Single base:column:Start case, decimal values')
 a=p.parse_args();exe=ROOT/'build/collection_review_native/hyper_versions183';r=verify_link(exe)
 auditpath=ROOT/'evidence/hyper183/Default_Roster_Source_Audit.json';audit=json.loads(auditpath.read_text());runtime=ROOT/'build/runtime/hyper'
 assert hashlib.sha256((runtime/'program.bin').read_bytes()).hexdigest()==audit['program_sha256']
 bases=list(range(18))+list(range(21,36));rows=[]
 for hero in bases:
  for column,normal in enumerate(audit['raw_rows']['normal'][hero]):
   if normal==255:continue
   if a.suite in {'normal','all'}:rows.append((hero,column,0,normal,0))
   hidden=audit['raw_rows']['Start'][hero][column]
   if a.suite in {'Start','all'}and hidden!=normal and hidden!=255:rows.append((hero,column,1,hidden,int(hidden in {0x58,0x59})))
 if a.case:
  requested=tuple(int(x)for x in a.case.split(':'));rows=[r for r in rows if r[:3]==requested];assert len(rows)==1,'Case is not in the own source tables'
 else:assert len(rows)=={'normal':85,'Start':19,'all':104}[a.suite]
 out=a.output.resolve();out.mkdir(parents=True,exist_ok=False);cases=out/'Source_Derived_Cases.txt';cases.write_text(''.join(' '.join(str(x)for x in r)+'\n'for r in rows))
 inputs=[x for x in runtime.rglob('*')if x.is_file()]+list((ROOT/'tests/hyper_reference_inputs').glob('*.txt'))+[auditpath,cases]
 before=file_records(inputs);command=[str(exe),str(ROOT),str(out),str(cases)]
 proof={'command':command,'artifact_sha256':r['artifact_sha256'],'artifact_bytes':exe.stat().st_size,'current_link_verified_before_run':True,'runtime_movies_and_oracles':before,'review_script_sha256':hashlib.sha256(Path(__file__).read_bytes()).hexdigest(),'cases':rows,'private_native':True,'Windows_runtime':False,'rendered_artwork_verified':False,'production_audio':True,'guest_RAM_assists':False,'state_resume':False,'fresh_recorded_replay_required':True}
 with(out/'Verification.log').open('w')as log:run=subprocess.run(command,cwd=ROOT,stdout=log,stderr=subprocess.STDOUT)
 unchanged=verify_files(before);proof.update(returncode=run.returncode,inputs_unchanged=unchanged,passed=run.returncode==0 and unchanged)
 (out/'Verification.json').write_text(json.dumps(proof,indent=2)+'\n');print((out/'Verification.log').read_text()[-9000:]);sys.exit(0 if proof['passed']else 1)
if __name__=='__main__':main()
