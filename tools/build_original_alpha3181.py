"""Content-bound Alpha3 original-menu static component; not a player build."""
import argparse,hashlib,json,shutil,subprocess
from pathlib import Path
from verified_module import ROOT,load_module
from build_cache_guard import compiler_identity,file_records,reusable_object,record_object,record_link,verify_link

def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--compiler',required=True);p.add_argument('--archiver',type=Path);p.add_argument('--work',type=Path);p.add_argument('--services-test',action='store_true');p.add_argument('--controls-test',action='store_true');p.add_argument('--state-test',action='store_true');p.add_argument('--source-data-test',action='store_true');p.add_argument('--contract-test',action='store_true');p.add_argument('--video',action='store_true');p.add_argument('--navigation-test',action='store_true');a=p.parse_args()
    if sum([a.services_test,a.controls_test,a.state_test,a.source_data_test,a.contract_test,a.navigation_test])>1:raise ValueError('Choose one private fixture')
    if a.video and not a.services_test:raise ValueError('Private video check requires original services fixture')
    fixture=a.services_test or a.controls_test or a.state_test or a.source_data_test or a.contract_test or a.navigation_test
    compiler=Path(shutil.which(a.compiler)or a.compiler).resolve(strict=True)
    archiver=(a.archiver or compiler.parent/'llvm-ar').resolve(strict=True)
    work=(a.work or ROOT/'build/original_alpha3181_windows').resolve();work.mkdir(parents=True,exist_ok=True)
    recipe_path=ROOT/'reference/original_options_alpha3181.json';recipe=json.loads(recipe_path.read_text())
    sha=lambda f:hashlib.sha256(f.read_bytes()).hexdigest()
    generator=ROOT/'tools/generate_original_alpha3181.py';shared=ROOT/'tools/generate_original_options157.py';audit=ROOT/'tools/audit_alpha3_native181.py'
    assert sha(generator)==recipe['generator_sha256']and sha(shared)==recipe['compiler_source_sha256']and sha(audit)==recipe['audit_source_sha256']
    module,data=load_module(253);assert sha(module)==recipe['source_sha256']
    for name,digest in recipe['outputs'].items():assert sha(ROOT/name)==digest,name
    flags=['-std=c++20','-O2','-ffunction-sections','-fdata-sections','-I'+str(ROOT/'src'),'-I'+str(ROOT/'cache/aot/native_options_alpha3')]
    sources=[ROOT/name for name in sorted(recipe['outputs'])if name.endswith('.cpp')];libraries=[]
    if fixture:
        if 'w64-mingw'in Path(a.compiler).name:raise ValueError('Service diagnostic requires a private native compiler')
        gold=json.loads((ROOT/'reference/original_options_gold157.json').read_text());assert sha(shared)==gold['source_generator_sha256']
        for name,digest in gold['outputs'].items():assert sha(ROOT/name)==digest
        sources += [ROOT/name for name in gold['outputs']if name.endswith('.cpp')]
        sources += [ROOT/'src/native_options'/name for name in ['original_gold_menu.cpp','original_menu_state.cpp','original_alpha3.cpp']]
        if a.controls_test:
            sources += [ROOT/'src/native_options/original_controls.cpp',ROOT/'tests/original_alpha3_controls181.cpp']
        else:sources += [ROOT/'tests'/('original_alpha3_navigation181.cpp'if a.navigation_test else'original_alpha3_data_source181.cpp'if a.source_data_test else'original_alpha3_contract181.cpp'if a.contract_test else'original_alpha3_state181.cpp'if a.state_test else'original_alpha3_services181.cpp')]
        if a.contract_test or a.navigation_test:sources += [ROOT/'src/native_options/original_save.cpp',ROOT/'src/game_options.cpp']
        flags += ['-I'+str(ROOT/'cache/aot/native_options_gold'),'-I'+str(ROOT/'cache/validation-sdk/include')]
        libraries=[ROOT/'cache/validation-sdk/lib/libsodium155.a']
        if a.video:
            flags+=['-DORIGINAL_MENU_VIDEO']
            sources += [ROOT/'src/native_options/original_menu_video.cpp',ROOT/'src/native_options/original_color_video.cpp']
            libraries += [ROOT/'cache/validation-sdk/lib/libSDL3.so.0']
    identity=compiler_identity(a.compiler);explicit=[compiler,generator,shared,audit,recipe_path,module];objects=[]
    for source in sources:
        stem=('test_'if source.parent==ROOT/'tests'else'')+source.stem
        obj=work/(stem+'.o');dep=obj.with_suffix('.d');key=hashlib.sha256(identity+json.dumps(flags).encode()+source.read_bytes()).hexdigest()
        if not reusable_object(obj,key):
            before=file_records([source,ROOT/'src/native_options/original_context.h',*explicit])
            subprocess.run([a.compiler,*flags,'-MMD','-MF',str(dep),'-c',str(source),'-o',str(obj)],cwd=ROOT,check=True)
            record_object(obj,key,source,dep,before,extra_inputs=explicit)
        objects.append(obj)
    if fixture:
        artifact=work/('original_alpha3_navigation181'if a.navigation_test else'original_alpha3_data_source181'if a.source_data_test else'original_alpha3_contract181'if a.contract_test else'original_alpha3_controls181'if a.controls_test else'original_alpha3_state181'if a.state_test else'original_alpha3_services181');command=[a.compiler,*map(str,objects),*map(str,libraries),'-Wl,--gc-sections','-Wl,-rpath,'+str(ROOT/'cache/validation-sdk/lib'),'-o',str(artifact)]
        subprocess.run(command,cwd=ROOT,check=True)
        for name in ['libstdc++.so','libgcc_s.so.1','libc.so']:
            lib=Path(subprocess.check_output([a.compiler,'-print-file-name='+name],text=True).strip()).resolve()
            if lib.is_file():libraries.append(lib)
        record_link(artifact,a.compiler,command,objects,[*libraries,*explicit]);verified=verify_link(artifact)
        print(json.dumps({'artifact':str(artifact),'bytes':artifact.stat().st_size,'sha256':verified['artifact_sha256'],'private_services_fixture':True,'title_entry_tested':False},indent=2));return
    artifact=work/'libOriginalAlpha3Menu.a';pending=work/'libOriginalAlpha3Menu.partial.a';command=[str(archiver),'rcsD',str(pending),*map(str,objects)]
    subprocess.run(command,cwd=ROOT,check=True);pending.replace(artifact)
    record_link(artifact,archiver,command,objects,[*explicit]);verified=verify_link(artifact)
    print(json.dumps({'artifact':str(artifact),'bytes':artifact.stat().st_size,'sha256':verified['artifact_sha256'],'objects':len(objects),'content_receipt_verified':True,'source_module':253,'runtime_wiring':False,'component_executed':False,'player_release':False},indent=2))
if __name__=='__main__':main()
