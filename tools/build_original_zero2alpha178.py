"""Content-bound static Zero2Alpha native-menu component build; no player claim."""
import argparse
import hashlib
import json
from pathlib import Path
import subprocess
import shutil

from build_cache_guard import (compiler_identity,file_records,reusable_object,
                              record_object,record_link,verify_link)
from verified_module import ROOT,load_module

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--compiler',required=True)
    parser.add_argument('--archiver',type=Path)
    parser.add_argument('--work',type=Path)
    parser.add_argument('--services-test',action='store_true')
    parser.add_argument('--contract-test',action='store_true')
    args=parser.parse_args()
    compiler=Path(shutil.which(args.compiler)or args.compiler).resolve(strict=True)
    archiver=(args.archiver or Path(args.compiler).parent/'llvm-ar').resolve(strict=True)
    fixture=args.services_test or args.contract_test
    if args.services_test and args.contract_test:raise ValueError('Choose one fixture')
    work=(args.work or ROOT/('build/original_zero2alpha178_contract'if args.contract_test else'build/original_zero2alpha178_services'if fixture else'build/original_zero2alpha178')).resolve();work.mkdir(parents=True,exist_ok=True)
    recipe_path=ROOT/'reference/original_options_zero2alpha178.json'
    recipe=json.loads(recipe_path.read_text())
    sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
    generator=ROOT/'tools/generate_original_zero2alpha178.py'
    shared=ROOT/'tools/generate_original_options157.py'
    assert sha(generator)==recipe['generator_sha256']
    assert sha(shared)==recipe['compiler_source_sha256']
    audit=ROOT/'tools/audit_zero2alpha_native178.py'
    assert sha(audit)==recipe['audit_source_sha256']
    module_path,module=load_module(348)
    assert hashlib.sha256(module).hexdigest()==recipe['source_sha256']
    for name,digest in recipe['outputs'].items():assert sha(ROOT/name)==digest
    flags=['-std=c++20','-O2','-ffunction-sections','-fdata-sections',
           '-I'+str(ROOT/'src'),'-I'+str(ROOT/'cache/aot/native_options_zero2alpha')]
    sources=[ROOT/name for name in sorted(recipe['outputs'])if name.endswith('.cpp')]
    libraries=[]
    if fixture:
        if 'w64-mingw'in Path(args.compiler).name:raise ValueError('Service fixture is private; use the native compiler, not a Windows player claim')
        gold_recipe=ROOT/'reference/original_options_gold157.json'
        gold=json.loads(gold_recipe.read_text())
        assert sha(shared)==gold['source_generator_sha256']
        for name,digest in gold['outputs'].items():assert sha(ROOT/name)==digest
        sources += [ROOT/name for name in gold['outputs']if name.endswith('.cpp')]
        sources += [ROOT/'src/native_options'/name for name in ['original_gold_menu.cpp','original_menu_state.cpp','original_zero2alpha.cpp']]
        if args.contract_test:
            sources += [ROOT/'src/native_options/original_save.cpp',ROOT/'src/native_options/original_controls.cpp',ROOT/'src/game_options.cpp',ROOT/'tests/original_zero2alpha_contract178.cpp']
        else:sources += [ROOT/'tests/original_zero2alpha_services178.cpp']
        flags += ['-I'+str(ROOT/'cache/aot/native_options_gold'),'-I'+str(ROOT/'cache/validation-sdk/include')]
        libraries=[ROOT/'cache/validation-sdk/lib/libsodium155.a']
    identity=compiler_identity(args.compiler);objects=[]
    explicit=[compiler,generator,shared,audit,recipe_path,module_path]
    for source in sources:
        stem=('test_'if source.parent==ROOT/'tests'else'')+source.stem
        obj=work/(stem+'.o');dep=obj.with_suffix('.d')
        key=hashlib.sha256(identity+json.dumps(flags).encode()+source.read_bytes()).hexdigest()
        if not reusable_object(obj,key):
            before=file_records([source,ROOT/'src/native_options/original_context.h',*explicit])
            subprocess.run([args.compiler,*flags,'-MMD','-MF',str(dep),'-c',str(source),'-o',str(obj)],check=True,cwd=ROOT)
            record_object(obj,key,source,dep,before,extra_inputs=explicit)
        objects.append(obj)
    if fixture:
        artifact=work/('original_zero2alpha_contract178'if args.contract_test else'original_zero2alpha_services178')
        command=[args.compiler,*map(str,objects),*map(str,libraries),'-Wl,--gc-sections','-o',str(artifact)]
        subprocess.run(command,check=True,cwd=ROOT)
        for name in ['libstdc++.so','libgcc_s.so.1','libc.so']:
            p=Path(subprocess.check_output([args.compiler,'-print-file-name='+name],text=True).strip()).resolve()
            if p.is_file():libraries.append(p)
        record_link(artifact,args.compiler,command,objects,[*libraries,*explicit])
        print(json.dumps({'artifact':str(artifact),'bytes':artifact.stat().st_size,'sha256':verify_link(artifact)['artifact_sha256'],'private_service_fixture':True,'title_path_tested':False},indent=2));return
    artifact=work/'libOriginalZero2AlphaMenu.a'
    pending=work/'libOriginalZero2AlphaMenu.partial.a'
    command=[str(archiver),'rcsD',str(pending),*map(str,objects)]
    subprocess.run(command,check=True,cwd=ROOT)
    pending.replace(artifact)
    record_link(artifact,archiver,command,objects,[compiler,generator,shared,recipe_path,module_path])
    verified=verify_link(artifact)
    print(json.dumps({'artifact':str(artifact),'bytes':artifact.stat().st_size,
                      'sha256':verified['artifact_sha256'],'objects':len(objects),
                      'content_receipt_verified':True,'player_wiring':False,
                      'native_menu_runtime_tested':False,'runtime_decoder':False},indent=2))

if __name__=='__main__':main()
