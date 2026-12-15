"""Check original hidden modes and capture raw native artwork with fresh input replay."""
import argparse,hashlib,json,subprocess,sys
from pathlib import Path
from verified_module import ROOT,load_module
from build_cache_guard import verify_link,file_records,verify_files

def main():
 p=argparse.ArgumentParser(description=__doc__)
 p.add_argument('--output',type=Path,required=True)
 p.add_argument('--suite',choices=['modes','art','all'],default='all')
 p.add_argument('--case',help='Single base:column:Start:mode case, decimal values')
 a=p.parse_args();exe=ROOT/'build/collection_review_native/hyper_modes_visual183';r=verify_link(exe)
 auditpath=ROOT/'evidence/hyper183/Default_Roster_Source_Audit.json';audit=json.loads(auditpath.read_text());runtime=ROOT/'build/runtime/hyper'
 assert hashlib.sha256((runtime/'program.bin').read_bytes()).hexdigest()==audit['program_sha256']
 modulepath,module=load_module(544);assert hashlib.sha256(module).hexdigest()==audit['module_sha256']
 eligibility=module[0x5c5510-0x1f0000:0x5c5510-0x1f0000+40]
 assert hashlib.sha256(eligibility).hexdigest()=='cb7088a7ef2959149f1e17fd9ea88b1c6dab9bd0c8411c63b68ec64bdeb72f23'
 eligible=[h for h,v in enumerate(eligibility)if v==1];assert len(eligible)==12
 rows=[]
 if a.suite in {'modes','all'}:
  for hero in eligible:
   column=audit['raw_rows']['normal'][hero].index(hero);rows.append((hero,column,0,hero,0,7))
  rows.extend([(2,3,1,36,0,254),(21,0,1,37,0,254)])
  rows.extend((0,3,0,0,0,mode)for mode in [4,5,6])
 if a.suite in {'art','all'}:rows.extend([(10,1,0,74,0,255),(10,1,1,88,1,255),(11,1,0,75,0,255),(11,1,1,89,1,255)])
 if a.case:
  requested=tuple(int(x)for x in a.case.split(':'));rows=[r for r in rows if (r[0],r[1],r[2],r[5])==requested];assert len(rows)==1,'Case is outside own original source contract'
 else:assert len(rows)=={'modes':17,'art':4,'all':21}[a.suite]
 out=a.output.resolve();out.mkdir(parents=True,exist_ok=False);cases=out/'Source_Derived_Cases.txt';cases.write_text(''.join(' '.join(str(x)for x in r)+'\n'for r in rows))
 inputs=[x for x in runtime.rglob('*')if x.is_file()]+list((ROOT/'tests/hyper_reference_inputs').glob('*.txt'))+[auditpath,cases]
 oracle=out/'Mode_Eligibility_Source_Oracle.json';oracle.write_text(json.dumps({'source_module_sha256':audit['module_sha256'],'table_virtual_address':'5C5510','table_module_offset':'3D5510','raw_bytes':eligibility.hex(),'sha256':hashlib.sha256(eligibility).hexdigest(),'eligible_normal_base_ids':eligible,'EXZERO3_restricted_special_IDs':[36,37],'EXZERO3_positive_cases':12,'restricted_Start_Right_attempts_required':3,'original_PS2_restriction_source_file_range':['31BC6C','31BE08'],'original_PS2_restriction_source_sha256':hashlib.sha256(module[0x31bc6c:0x31be08]).hexdigest(),'original_restriction_rule':'selected ID>=36 or eligibility[base]==0 selects the restricted navigation row; Shin36 and EXBalrog37 cannot take mode7' ,'EXZERO3_cursor':7,'S_ISM_cursors':[4,5,6],'artwork_acceptance_pending_actual_inspection':True},indent=2)+'\n');inputs += [modulepath,oracle]
 before=file_records(inputs);command=[str(exe),str(ROOT),str(out),str(cases)]
 proof={'command':command,'artifact_sha256':r['artifact_sha256'],'artifact_bytes':exe.stat().st_size,'current_link_verified_before_run':True,'runtime_movies_and_oracles':before,'review_script_sha256':hashlib.sha256(Path(__file__).read_bytes()).hexdigest(),'cases':rows,'private_native':True,'Windows_runtime':False,'rendered_artwork_verified':False,'production_audio':True,'guest_RAM_assists':False,'state_resume':False,'fresh_recorded_replay_required':True}
 with(out/'Verification.log').open('w')as log:run=subprocess.run(command,cwd=ROOT,stdout=log,stderr=subprocess.STDOUT)
 unchanged=verify_files(before);proof.update(returncode=run.returncode,inputs_unchanged=unchanged,passed=run.returncode==0 and unchanged)
 (out/'Verification.json').write_text(json.dumps(proof,indent=2)+'\n');print((out/'Verification.log').read_text()[-9000:]);sys.exit(0 if proof['passed']else 1)
if __name__=='__main__':main()
