"""Content-bound private build for original native OPTION C; not a player."""
import hashlib,json,subprocess,sys
from pathlib import Path
from build_cache_guard import compiler_identity,reusable_object,file_records,record_object,record_link,verify_link
ROOT=Path(__file__).resolve().parents[1]
def main():
    video='--video'in sys.argv
    compiler=sys.argv[sys.argv.index('--compiler')+1]if '--compiler'in sys.argv else'g++'
    work=ROOT/('build/original_options158_video'if video else'build/original_options157');work.mkdir(exist_ok=True)
    flags=['-std=c++20','-O2','-I'+str(ROOT/'src'),'-I'+str(ROOT/'cache/aot/native_options_gold')]
    trace='--trace'in sys.argv;menu='--menu-test'in sys.argv;services='--services-test'in sys.argv;state='--state-test'in sys.argv
    test='original_menu_state166'if state else'original_menu_services158'if services else'original_gold_menu158'if menu else'native_original_menu_trace157'if trace else'native_original_options157'
    identity=compiler_identity(compiler);sources=sorted((ROOT/'cache/aot/native_options_gold').glob('*.cpp'))+[ROOT/('tests/'+test+'.cpp')];objects=[]
    if menu or services or state:sources += [ROOT/'src/native_options/original_gold_menu.cpp',ROOT/'src/native_options/original_menu_state.cpp']
    if services:sources += [ROOT/'src/native_options/original_save.cpp',ROOT/'src/game_options.cpp']
    libraries=[]
    if menu or services or state:
        flags+=['-I'+str(ROOT/'cache/validation-sdk/include'),'-ffunction-sections','-fdata-sections']
        libraries=[ROOT/'cache/validation-sdk/lib/libsodium155.a']
    if video:
        if not services:raise ValueError('Video reference requires --services-test')
        flags+=['-DORIGINAL_MENU_VIDEO']
        sources += [ROOT/'src/native_options/original_menu_video.cpp',ROOT/'src/native_options/original_color_video.cpp']
        libraries.insert(0,ROOT/'cache/validation-sdk/lib/libSDL3.so.0')
    recipe=json.loads((ROOT/'reference/original_options_gold157.json').read_text())
    for rel,digest in recipe['outputs'].items():assert hashlib.sha256((ROOT/rel).read_bytes()).hexdigest()==digest
    assert hashlib.sha256((ROOT/'tools/generate_original_options157.py').read_bytes()).hexdigest()==recipe['source_generator_sha256']
    for source in sources:
        stem=('test_'if source.parent==ROOT/'tests'else'')+source.stem
        obj=work/(stem+'.o');dep=obj.with_suffix('.d');key=hashlib.sha256(identity+json.dumps(flags).encode()+source.read_bytes()).hexdigest()
        if not reusable_object(obj,key):
            before=file_records([source,ROOT/'src/native_options/original_context.h',ROOT/'cache/aot/native_options_gold/original_menu.h'])
            subprocess.run([compiler,*flags,'-MMD','-MF',str(dep),'-c',str(source),'-o',str(obj)],check=True,cwd=ROOT)
            record_object(obj,key,source,dep,before)
        objects.append(obj)
    exe=work/test;command=[compiler,*map(str,objects),*map(str,libraries),'-Wl,-rpath,'+str(ROOT/'cache/validation-sdk/lib'),*(['-Wl,--gc-sections']if services else[]),'-o',str(exe)]
    subprocess.run(command,check=True,cwd=ROOT)
    for name in ['libstdc++.so','libgcc_s.so.1','libc.so']:
        p=Path(subprocess.check_output([compiler,'-print-file-name='+name],text=True).strip()).resolve()
        if p.is_file():libraries.append(p)
    record_link(exe,compiler,command,objects,libraries);print(verify_link(exe)['artifact_sha256'])
if __name__=='__main__':main()
