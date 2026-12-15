"""Content-bound standalone check of existing/extended local state envelopes."""
import hashlib,subprocess
from pathlib import Path
from build_cache_guard import compiler_identity,reusable_object,dependencies,file_records,record_object,record_link,verify_link
ROOT=Path(__file__).resolve().parents[1]
def main():
    compiler='g++';work=ROOT/'build/state_envelope167';work.mkdir(exist_ok=True)
    source=ROOT/'tests/state_with_frame.cpp';obj=work/'test_state_with_frame.o';dep=obj.with_suffix('.d')
    flags=['-std=c++20','-O2','-I'+str(ROOT/'cache/validation-sdk/include')]
    key=hashlib.sha256(compiler_identity(compiler)+repr(flags).encode()+source.read_bytes()).hexdigest()
    if not reusable_object(obj,key):
        before=file_records(dependencies(source,dep if dep.exists()else None))
        subprocess.run([compiler,*flags,'-MMD','-MF',str(dep),'-c',str(source),'-o',str(obj)],check=True)
        record_object(obj,key,source,dep,before)
    libraries=[ROOT/'cache/validation-sdk/lib/libsodium155.a'];exe=work/'state_with_frame';command=[compiler,str(obj),str(libraries[0]),'-o',str(exe)]
    subprocess.run(command,check=True)
    for name in ['libstdc++.so','libgcc_s.so.1','libc.so']:
        p=Path(subprocess.check_output([compiler,'-print-file-name='+name],text=True).strip()).resolve()
        if p.is_file():libraries.append(p)
    record_link(exe,compiler,command,[obj],libraries);print(verify_link(exe)['artifact_sha256'])
if __name__=='__main__':main()
