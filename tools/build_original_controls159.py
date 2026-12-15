"""Content-bound private build for the original Gold control adapter."""
import json,subprocess
from pathlib import Path
from build_cache_guard import compiler_identity,reusable_object,dependencies,file_records,record_object,record_link,verify_link
ROOT=Path(__file__).resolve().parents[1]
def main():
    compiler='g++';work=ROOT/'build/original_controls159';work.mkdir(exist_ok=True)
    flags=['-std=c++20','-O1','-I'+str(ROOT/'src'),'-I'+str(ROOT/'cache/validation-sdk/include'),
           '-I'+str(ROOT/'third_party/RecompHostKit/include')]
    sources=[ROOT/'src/native_options/original_controls.cpp',ROOT/'third_party/RecompHostKit/src/input.cpp',ROOT/'tests/original_controls159.cpp']
    identity=compiler_identity(compiler);objects=[]
    for source in sources:
        stem=('test_'if source.parent==ROOT/'tests'else'')+source.stem
        obj=work/(stem+'.o');dep=obj.with_suffix('.d');key=identity.decode()+repr(flags)
        if not reusable_object(obj,key):
            before=file_records(dependencies(source,dep if dep.exists()else None))
            subprocess.run([compiler,*flags,'-MMD','-MF',str(dep),'-c',str(source),'-o',str(obj)],check=True,cwd=ROOT)
            record_object(obj,key,source,dep,before)
        objects.append(obj)
    libraries=[ROOT/'cache/validation-sdk/lib/libSDL3.so.0']
    exe=work/'original_controls159';command=[compiler,*map(str,objects),*map(str,libraries),'-Wl,-rpath,'+str(ROOT/'cache/validation-sdk/lib'),'-o',str(exe)]
    subprocess.run(command,check=True,cwd=ROOT)
    for name in ['libstdc++.so','libgcc_s.so.1','libc.so']:
        p=Path(subprocess.check_output([compiler,'-print-file-name='+name],text=True).strip()).resolve()
        if p.is_file():libraries.append(p)
    record_link(exe,compiler,command,objects,libraries);print(verify_link(exe)['artifact_sha256'])
if __name__=='__main__':main()
