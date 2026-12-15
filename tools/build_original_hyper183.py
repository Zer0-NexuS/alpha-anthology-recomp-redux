"""Content-bound original Hyper menu component; private probe, no player release."""
import argparse,hashlib,json,shutil,subprocess
from pathlib import Path
from verified_module import ROOT,load_module
from build_cache_guard import compiler_identity,file_records,reusable_object,record_object,record_link,verify_link

def main():
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('--compiler',required=True);p.add_argument('--work',type=Path,required=True);p.add_argument('--probe',action='store_true');p.add_argument('--state-test',action='store_true');p.add_argument('--controls-test',action='store_true');p.add_argument('--contract-test',action='store_true');a=p.parse_args();a.probe=a.probe or a.controls_test or a.contract_test or a.state_test
 compiler=Path(shutil.which(a.compiler)or a.compiler).resolve(strict=True);work=a.work.resolve();work.mkdir(parents=True,exist_ok=True)
 sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest();recipe_path=ROOT/'reference/original_options_hyper183.json';recipe=json.loads(recipe_path.read_text())
 generator=ROOT/'tools/generate_original_hyper183.py';shared=ROOT/'tools/generate_original_options157.py';audit=ROOT/'tools/audit_hyper_native183.py'
 assert sha(generator)==recipe['generator_sha256']and sha(shared)==recipe['compiler_source_sha256']and sha(audit)==recipe['audit_source_sha256']
 module,_=load_module(544);assert sha(module)==recipe['source_sha256']
 for path,digest in recipe['outputs'].items():assert sha(ROOT/path)==digest,path
 sources=[ROOT/name for name in sorted(recipe['outputs'])if name.endswith('.cpp')];libraries=[]
 flags=['-std=c++20','-O2','-ffunction-sections','-fdata-sections','-I'+str(ROOT/'src'),'-I'+str(ROOT/'cache/aot/native_options_hyper')]
 if a.probe:
  if 'w64-mingw'in Path(a.compiler).name:raise ValueError('Private probe requires a native compiler')
  gold=json.loads((ROOT/'reference/original_options_gold157.json').read_text());assert sha(shared)==gold['source_generator_sha256']
  for path,digest in gold['outputs'].items():assert sha(ROOT/path)==digest
  sources += [ROOT/name for name in gold['outputs']if name.endswith('.cpp')]
  sources += [ROOT/'src/native_options'/name for name in ['original_gold_menu.cpp','original_menu_state.cpp','original_hyper.cpp']]+[ROOT/('tests/original_hyper_contract183.cpp'if a.contract_test else'tests/original_hyper_state183.cpp'if a.state_test else'tests/original_hyper_probe183.cpp')]
  flags+=['-I'+str(ROOT/'cache/aot/native_options_gold'),'-I'+str(ROOT/'cache/validation-sdk/include')];libraries=[ROOT/'cache/validation-sdk/lib/libsodium155.a']
 if a.contract_test:sources += [ROOT/'src/native_options/original_save.cpp',ROOT/'src/game_options.cpp']
 if a.controls_test:sources=[ROOT/'src/native_options/original_controls.cpp',ROOT/'tests/original_hyper_controls183.cpp']
 identity=compiler_identity(a.compiler);explicit=[compiler,generator,shared,audit,recipe_path,module,Path(__file__).resolve()];objects=[]
 if a.probe:
  oracle=ROOT/'evidence/hyper183/Original_Palette_Oracle.json';vectors=ROOT/'cache/tests/hyper_palette_vectors183.bin';proof=json.loads(oracle.read_text());assert sha(vectors)==proof['vector_sha256'];explicit += [oracle,vectors,ROOT/'tools/audit_hyper_palette183.py']
 if a.controls_test:
  for name in ['hyper','upper','alpha3','alpha','gold','alpha2','zero2alpha']:explicit.append(ROOT/'cache/menu/native-options'/(name+'.module'))
  for name in ['hyper_controller_vectors183.bin','upper_controller_vectors182.bin','alpha3_controller_vectors181.bin','alpha_controller_vectors180.bin','gold_controller_vectors159.bin','alpha2_controller_vectors176.bin','zero2alpha_controller_vectors178.bin']:explicit.append(ROOT/'cache/tests'/name)
  proof=json.loads((ROOT/'evidence/hyper183/Original_Hyper_Controller_Vectors.json').read_text());assert sha(ROOT/'cache/tests/hyper_controller_vectors183.bin')==proof['vector_sha256'];explicit.append(ROOT/'tools/verify_hyper_controls183.py')
 for source in sources:
  obj=work/(('test_'if source.parent==ROOT/'tests'else'')+source.stem+'.o');dep=obj.with_suffix('.d');key=hashlib.sha256(identity+json.dumps(flags).encode()+source.read_bytes()).hexdigest()
  if not reusable_object(obj,key):
   before=file_records([source,ROOT/'src/native_options/original_context.h',*explicit]);subprocess.run([a.compiler,*flags,'-MMD','-MF',str(dep),'-c',str(source),'-o',str(obj)],cwd=ROOT,check=True);record_object(obj,key,source,dep,before,extra_inputs=explicit)
  objects.append(obj)
 if a.probe:
  linker=a.compiler;artifact=work/('original_hyper_contract183'if a.contract_test else'original_hyper_state183'if a.state_test else'original_hyper_controls183'if a.controls_test else'original_hyper_probe183');command=[a.compiler,*map(str,objects),*map(str,libraries),'-Wl,--gc-sections','-o',str(artifact)];subprocess.run(command,check=True)
  for name in ['libstdc++.so','libgcc_s.so.1','libc.so']:
   lib=Path(subprocess.check_output([a.compiler,'-print-file-name='+name],text=True).strip()).resolve()
   if lib.is_file():libraries.append(lib)
 else:
  artifact=work/'libOriginalHyperMenu.a';archiver=compiler.parent/'llvm-ar';linker=str(archiver);command=[str(archiver),'rcsD',str(artifact),*map(str,objects)];subprocess.run(command,check=True)
 record_link(artifact,linker,command,objects,[*libraries,*explicit]);r=verify_link(artifact);print(json.dumps({'artifact':str(artifact),'bytes':artifact.stat().st_size,'sha256':r['artifact_sha256'],'objects':len(objects),'probe':a.probe,'player_wiring':False,'palette_export_acceptance':False},indent=2))

if __name__=='__main__':main()
