"""Content-bound private display/reference diagnostic; not a player."""
import hashlib,json,subprocess
from pathlib import Path
from build_cache_guard import compiler_identity,reusable_object,dependencies,file_records,record_object,record_link,verify_link
ROOT=Path(__file__).resolve().parents[1]
def main():
    recipe=json.loads((ROOT/'reference/original_options_gold157.json').read_text())
    sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
    for rel,digest in recipe['outputs'].items():assert sha(ROOT/rel)==digest
    assert sha(ROOT/'tools/generate_original_options157.py')==recipe['source_generator_sha256']
    compiler='g++';work=ROOT/'build/original_display163';work.mkdir(exist_ok=True)
    flags=['-std=c++20','-O2','-I'+str(ROOT/'src'),'-I'+str(ROOT/'cache/aot/native_options_gold'),'-I'+str(ROOT/'cache/tests'),'-I'+str(ROOT/'cache/validation-sdk/include')]
    sources=sorted((ROOT/'cache/aot/native_options_gold').glob('*.cpp'))+[ROOT/'src/native_options/original_display.cpp',ROOT/'src/native_options/original_display_video.cpp',ROOT/'tests/original_display163.cpp']
    identity=compiler_identity(compiler);objects=[]
    for source in sources:
        stem=('test_'if source.parent==ROOT/'tests'else'')+source.stem;obj=work/(stem+'.o');dep=obj.with_suffix('.d');key=hashlib.sha256(identity+repr(flags).encode()+source.read_bytes()).hexdigest()
        if not reusable_object(obj,key):
            before=file_records(dependencies(source,dep if dep.exists()else None))
            subprocess.run([compiler,*flags,'-MMD','-MF',str(dep),'-c',str(source),'-o',str(obj)],check=True,cwd=ROOT)
            record_object(obj,key,source,dep,before)
        objects.append(obj)
    libs=[ROOT/'cache/validation-sdk/lib/libSDL3.so.0',ROOT/'cache/validation-sdk/lib/libsodium155.a'];exe=work/'original_display163'
    command=[compiler,*map(str,objects),*map(str,libs),'-Wl,-rpath,'+str(ROOT/'cache/validation-sdk/lib'),'-o',str(exe)]
    subprocess.run(command,check=True,cwd=ROOT)
    for name in ['libstdc++.so','libgcc_s.so.1','libc.so']:
        p=Path(subprocess.check_output([compiler,'-print-file-name='+name],text=True).strip()).resolve()
        if p.is_file():libs.append(p)
    record_link(exe,compiler,command,objects,libs);print(verify_link(exe)['artifact_sha256'])
if __name__=='__main__':main()
