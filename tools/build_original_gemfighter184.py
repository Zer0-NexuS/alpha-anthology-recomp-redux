"""Content-bound private Gem Fighter original-menu component/probe builder."""
import argparse
import hashlib
import json
from pathlib import Path
import shutil
import subprocess
from verified_module import ROOT,load_module
from build_cache_guard import compiler_identity,file_records,reusable_object,record_object,record_link,verify_link

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--compiler',required=True);p.add_argument('--work',type=Path,required=True)
    tests=p.add_mutually_exclusive_group()
    tests.add_argument('--probe',action='store_true')
    tests.add_argument('--contract-test',action='store_true')
    tests.add_argument('--defaults-test',action='store_true')
    tests.add_argument('--color-test',action='store_true')
    tests.add_argument('--controls-test',action='store_true');a=p.parse_args()
    fixture=a.probe or a.contract_test or a.controls_test or a.color_test or a.defaults_test
    compiler=Path(shutil.which(a.compiler)or a.compiler).resolve(strict=True)
    work=a.work.resolve();work.mkdir(parents=True,exist_ok=True)
    sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
    recipe_path=ROOT/'reference/original_options_gemfighter184.json';recipe=json.loads(recipe_path.read_text())
    generator=ROOT/'tools/generate_original_gemfighter184.py';shared=ROOT/'tools/generate_original_options157.py'
    audit=ROOT/'tools/audit_gemfighter_native184.py'
    assert sha(generator)==recipe['generator_sha256']and sha(shared)==recipe['shared_emitter_sha256']and sha(audit)==recipe['audit_sha256']
    module,_=load_module(536);resident,_=load_module(203)
    assert sha(module)==recipe['source_sha256']and sha(resident)==recipe['resident_sha256']
    for name,digest in recipe['outputs'].items():assert sha(ROOT/name)==digest,name
    sources=[ROOT/name for name in sorted(recipe['outputs'])if name.endswith('.cpp')]
    flags=['-std=c++20','-O2','-ffunction-sections','-fdata-sections','-I'+str(ROOT/'src'),
           '-I'+str(ROOT/'cache/aot/native_options_gemfighter')]
    explicit=[compiler,generator,shared,audit,recipe_path,module,resident,Path(__file__).resolve()]
    libraries=[]
    if fixture:
        if 'w64-mingw'in Path(a.compiler).name:raise ValueError('Private probe requires a native compiler')
        gold_path=ROOT/'reference/original_options_gold157.json';gold=json.loads(gold_path.read_text())
        assert sha(shared)==gold['source_generator_sha256']
        for name,digest in gold['outputs'].items():assert sha(ROOT/name)==digest,name
        sources += [ROOT/name for name in sorted(gold['outputs'])if name.endswith('.cpp')]
        sources += [ROOT/'src/native_options'/name for name in ['original_gold_menu.cpp','original_menu_state.cpp','original_gemfighter.cpp']]
        if a.defaults_test:
            sources += [ROOT/'src/game_options.cpp',ROOT/'src/native_options/original_save.cpp',ROOT/'tests/original_gemfighter_defaults184.cpp']
        elif a.contract_test:
            sources += [ROOT/'src/game_options.cpp',ROOT/'src/game_records.cpp',ROOT/'src/native_options/original_save.cpp',ROOT/'tests/original_gemfighter_contract184.cpp']
        elif a.controls_test:
            sources += [ROOT/'src/native_options/original_controls.cpp',ROOT/'tests/original_gemfighter_controls184.cpp']
        elif a.color_test:sources += [ROOT/'tests/original_gemfighter_color184.cpp']
        else:sources += [ROOT/'tests/original_gemfighter_probe184.cpp']
        flags += ['-I'+str(ROOT/'cache/aot/native_options_gold'),'-I'+str(ROOT/'cache/validation-sdk/include')]
        libraries=[ROOT/'cache/validation-sdk/lib/libsodium155.a']
        oracle=ROOT/'evidence/gemfighter184/Original_Data_Oracle.json';proof=json.loads(oracle.read_text())
        vectors=ROOT/'cache/tests/gemfighter_palette_vectors184.bin';assert sha(vectors)==proof['vectors']['palette']['sha256']
        explicit += [gold_path,oracle,vectors,ROOT/'tools/audit_gemfighter_data184.py']
        if a.contract_test:
            extended=ROOT/'evidence/gemfighter184/Original_Extended_Oracle.json';proof=json.loads(extended.read_text())
            for key,name in [('extended','gemfighter_extended_vectors184.bin'),('record_import','gemfighter_record_import_vectors184.bin')]:
                vector=ROOT/'cache/tests'/name;assert sha(vector)==proof['vectors'][key]['sha256'];explicit.append(vector)
            explicit += [extended,ROOT/'tools/audit_gemfighter_extended184.py']
        if a.controls_test:
            for name in ['gemfighter_controller_vectors184.bin','hyper_controller_vectors183.bin','upper_controller_vectors182.bin','alpha3_controller_vectors181.bin','alpha_controller_vectors180.bin','gold_controller_vectors159.bin','alpha2_controller_vectors176.bin','zero2alpha_controller_vectors178.bin']:explicit.append(ROOT/'cache/tests'/name)
            proof=json.loads((ROOT/'evidence/gemfighter184/Original_Controller_Vectors.json').read_text())
            assert sha(ROOT/'cache/tests/gemfighter_controller_vectors184.bin')==proof['vector_sha256']
            explicit += [ROOT/'evidence/gemfighter184/Original_Controller_Vectors.json',ROOT/'tools/verify_gemfighter_controls184.py']
    identity=compiler_identity(a.compiler);objects=[]
    for index,source in enumerate(sources):
        obj=work/(('test_'if source.parent==ROOT/'tests'else'')+source.stem+'.o');dep=obj.with_suffix('.d')
        key=hashlib.sha256(identity+json.dumps(flags).encode()+source.read_bytes()).hexdigest()
        if not reusable_object(obj,key):
            before=file_records([source,ROOT/'src/native_options/original_context.h',*explicit])
            subprocess.run([a.compiler,*flags,'-MMD','-MF',str(dep),'-c',str(source),'-o',str(obj)],cwd=ROOT,check=True)
            record_object(obj,key,source,dep,before,extra_inputs=explicit)
        objects.append(obj)
        if(index+1)%8==0:print('Original Gem objects',index+1,'/',len(sources),flush=True)
    if fixture:
        artifact=work/('original_gemfighter_defaults184'if a.defaults_test else'original_gemfighter_contract184'if a.contract_test else'original_gemfighter_controls184'if a.controls_test else'original_gemfighter_color184'if a.color_test else'original_gemfighter_probe184');linker=a.compiler
        command=[a.compiler,*map(str,objects),*map(str,libraries),'-Wl,--gc-sections','-o',str(artifact)]
        subprocess.run(command,check=True)
        for name in ['libstdc++.so','libgcc_s.so.1','libc.so']:
            lib=Path(subprocess.check_output([a.compiler,'-print-file-name='+name],text=True).strip()).resolve()
            if lib.is_file():libraries.append(lib)
    else:
        artifact=work/'libOriginalGemFighterMenu.a';archiver=compiler.parent/'llvm-ar';linker=str(archiver)
        command=[str(archiver),'rcsD',str(artifact),*map(str,objects)];subprocess.run(command,check=True)
    record_link(artifact,linker,command,objects,[*libraries,*explicit]);receipt=verify_link(artifact)
    print(json.dumps({'artifact':str(artifact),'bytes':artifact.stat().st_size,'sha256':receipt['artifact_sha256'],
                      'objects':len(objects),'private_probe':a.probe,'private_contract':a.contract_test,'private_controls':a.controls_test,'private_color':a.color_test,'player_wiring':False,'runtime_accepted':False},indent=2))

if __name__=='__main__':main()
