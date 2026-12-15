"""Content-bound private GPU-versus-board Color Edit diagnostic; not a player."""
import hashlib,json,subprocess,sys
from pathlib import Path
from build_cache_guard import compiler_identity,reusable_object,dependencies,file_records,record_object,record_link,verify_link
ROOT=Path(__file__).resolve().parents[1]
def main():
    compiler=sys.argv[sys.argv.index('--compiler')+1]if '--compiler'in sys.argv else'g++'
    alpha2='--alpha2'in sys.argv
    zero2alpha='--zero2alpha'in sys.argv
    alpha='--alpha'in sys.argv
    alpha3='--alpha3'in sys.argv
    gemfighter='--gemfighter'in sys.argv
    if sum([alpha,alpha2,zero2alpha,alpha3,gemfighter])>1:raise ValueError('Choose one original title')
    name='original_gemfighter_color_pixels184'if gemfighter else'original_alpha3_color181'if alpha3 else'original_alpha_color179'if alpha else'original_zero2alpha_color178'if zero2alpha else'original_alpha2_color176'if alpha2 else'original_color164'
    work=ROOT/('build/'+name);work.mkdir(exist_ok=True)
    flags=['-std=c++20','-O0','-ffunction-sections','-fdata-sections','-I'+str(ROOT/'src'),'-I'+str(ROOT/'cache/validation-sdk/include')]
    sources=[ROOT/'src/native_options/original_color_video.cpp',ROOT/'third_party/cps2recomp/video/video.cpp',ROOT/('tests/'+name+'.cpp')]
    identity=compiler_identity(compiler);objects=[]
    for source in sources:
        stem=('test_'if source.parent==ROOT/'tests'else'')+source.stem;obj=work/(stem+'.o');dep=obj.with_suffix('.d');key=hashlib.sha256(identity+repr(flags).encode()+source.read_bytes()).hexdigest()
        if not reusable_object(obj,key):
            before=file_records(dependencies(source,dep if dep.exists()else None))
            subprocess.run([compiler,*flags,'-MMD','-MF',str(dep),'-c',str(source),'-o',str(obj)],check=True,cwd=ROOT)
            record_object(obj,key,source,dep,before)
        objects.append(obj)
    libs=[ROOT/'cache/validation-sdk/lib/libSDL3.so.0',ROOT/'cache/validation-sdk/lib/libsodium155.a'];exe=work/name
    command=[compiler,*map(str,objects),*map(str,libs),'-Wl,--gc-sections','-Wl,-rpath,'+str(ROOT/'cache/validation-sdk/lib'),'-o',str(exe)]
    subprocess.run(command,check=True,cwd=ROOT)
    for name in ['libstdc++.so','libgcc_s.so.1','libc.so']:
        p=Path(subprocess.check_output([compiler,'-print-file-name='+name],text=True).strip()).resolve()
        if p.is_file():libs.append(p)
    record_link(exe,compiler,command,objects,libs);print(verify_link(exe)['artifact_sha256'])
if __name__=='__main__':main()
