#!/usr/bin/env python3
"""Cross-build the strict native Saturn desktop using a real Windows x64 SDK."""
import argparse
import concurrent.futures
import hashlib
import io
import json
import re
from pathlib import Path
import shutil
import subprocess
import tarfile
import threading
import zipfile
from build_saturn_desktop import ROOT,REF,MAIN,SOUND
from build_cache_guard import compiler_identity,reusable_object,record_object,record_link,file_records,dependencies,verify_link

def sha(path):return hashlib.sha256(path.read_bytes()).hexdigest()
def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--compiler',type=Path,required=True,help='LLVM-MinGW x86_64 C compiler')
    p.add_argument('--work',type=Path,default=ROOT/'build/saturn_windows')
    p.add_argument('--jobs',type=int,default=2)
    p.add_argument('--sound-root',type=Path,default=ROOT/'PrivateRestore/alpha-saturn-sound',help='Current native sound source tree; never infer a previous temporary build')
    p.add_argument('--cpu-backend',choices=['mednafen','aot'],default='mednafen')
    p.add_argument('--disc-edition',action='store_true',help='Use the supplied disc for both CPUs; include no translated game code')
    p.add_argument('--preflight',action='store_true')
    p.add_argument('--migrate-cache',type=Path,help='Verify old Windows objects against the durable checkpoint-80 source manifest and recorded object hashes')
    a=p.parse_args();a.work.mkdir(parents=True,exist_ok=True)
    SOUND=a.sound_root.resolve()
    if not (SOUND/'native_sound_core.c').is_file() or not (SOUND/'generated/registry.c').is_file():
        raise ValueError('Current Saturn native sound sources are missing: '+str(SOUND))
    match=re.search(r'^#define ALPHA_BETA_LABEL "([^"]+)"$',(ROOT/'src/build_version.h').read_text(),re.M)
    if not match:raise ValueError('Missing collection beta label')
    if a.disc_edition and a.cpu_backend!='mednafen':p.error('The disc edition requires the Mednafen CPU backend')
    label=match[1]+(' Disc Edition' if a.disc_edition else '')
    log_label=label.replace(' ','-')+'-Saturn-'+a.cpu_backend+'-D3D11'
    subprocess.run(["python3",str(ROOT/"tools/precompile_saturn_shaders.py")],check=True)
    cc=str(a.compiler);cxx=cc+'++' if cc.endswith('clang') else cc.replace('gcc','g++')
    version=subprocess.check_output([cc,'--version'],text=True)
    vendor=ROOT/'third_party/RecompHostKit/vendor/windows';libchdr=ROOT/'third_party/libchdr';kit=ROOT/'third_party/RecompHostKit'
    include=[REF/'include',ROOT/'src/saturn',ROOT/'tools',ROOT/'third_party/SaturnRecomp/runner/include',ROOT/'third_party/SaturnRecomp/recompiler/include',ROOT/'third_party/SaturnRecomp/external/sh2-recomp-core/common',libchdr/'include',libchdr/'deps/lzma-25.01/include',vendor/'include',kit/'include']
    if a.cpu_backend=='mednafen':
        subprocess.run(['python3',str(ROOT/'tools/generate_saturn_mednafen.py')],check=True,stdout=subprocess.DEVNULL)
        include += [ROOT/'build/saturn_mednafen',ROOT/'third_party/mednafen-1.32.1/src/ss']
    subprocess.run(['python3',str(ROOT/'tools/generate_saturn_gpu_platform.py')],check=True)
    gpu=ROOT/'build/saturn_gpu_platform'
    common=['-O2','-ffunction-sections','-fdata-sections','-D_FILE_OFFSET_BITS=64','-DSODIUM_STATIC',*(['-DALPHA_SATURN_MEDNAFEN'] if a.cpu_backend=='mednafen' else []),*['-I'+str(i) for i in include]]
    platform=[ROOT/'third_party/SaturnRecomp/runner/src'/(n+'.c') for n in ['scu_dsp','m68k_bus','scsp','scsp_dsp','sound']]
    platform += [REF/(n+'.c') for n in ['smpc','disc','cdblock']]
    platform += [ROOT/'src/saturn'/(n+'.c') for n in ['native_boot','native_save','loading','chd_disc','translation','controller_ports','viewport','native_word_format','runtime']]
    platform += [ROOT/'third_party/SaturnRecomp/recompiler/src/game_config.c',*[gpu/n for n in ['vdp1_gpu.c','bus_gpu.c','vdp2_geometry.c']]]
    chd=[*sorted((libchdr/'src').glob('*.c')),libchdr/'deps/lzma-25.01/src/LzmaDec.c',libchdr/'deps/miniz-3.1.1/miniz.c',libchdr/'deps/zstd-1.5.7/zstddeclib.c']
    main=[MAIN/'native_core.c',*sorted((MAIN/'generated').glob('aot_*.c')),MAIN/'generated/registry.c']
    if a.cpu_backend=='mednafen':main=[ROOT/'src/saturn/mednafen_cpu.cpp']
    sound=[SOUND/'native_sound_core.c',*sorted((SOUND/'generated').glob('sound_*.c')),SOUND/'generated/registry.c']
    if a.disc_edition:sound=[REF/'m68k.c']
    host=[ROOT/'src/saturn_desktop.cpp',ROOT/'src/saturn/session.cpp',ROOT/'src/saturn/backup_store.cpp',ROOT/'src/saturn/gpu_canvas.cpp',ROOT/'src/saturn/d3d11_video.cpp',ROOT/'src/saturn/d3d11_selftest.cpp',ROOT/'src/saturn/startup_trace.cpp',ROOT/'src/presentation_options.cpp',*[kit/'src'/n for n in ['menu.cpp','input.cpp','overlay_sdl.cpp']]]
    tasks=[]
    for group,sources,compiler,extra in [('platform',platform,cc,[]),('chd',chd,cc,[]),('main',main,cxx if a.cpu_backend=='mednafen' else cc,['-I'+str(MAIN/'generated')]),('sound',sound,cc,['-I'+str(SOUND/'generated')]),('host',host,cxx,[])]:
        for source in sources:tasks.append((group,source,compiler,extra))
    if a.preflight:tasks=[t for t in tasks if t[0] not in ['main','sound'] or t[1].name in ['native_core.c','native_sound_core.c','aot_0000.c','sound_0000.c']]
    # Compiler-generated dependencies avoid rebuilding every CPU translation
    # unit for an unrelated carousel header. Changed sources, ABI headers and
    # policy includes still invalidate each object that actually uses them.
    if a.migrate_cache:raise ValueError('Legacy cache migration lacks content-bound object receipts; rebuild instead')
    compiler_ids={c:compiler_identity(c) for c in {cc,cxx}}
    reused=0;migrated=0;rebuilt=0;counts_lock=threading.Lock();input_records={}
    def compile_one(task):
        nonlocal reused,migrated,rebuilt
        group,source,compiler,extra=task;directory=a.work/'objects'/group;directory.mkdir(parents=True,exist_ok=True)
        obj=directory/(source.stem+'.o');stamp=obj.with_suffix('.sha256');dep=obj.with_suffix('.d')
        gpu_names={'runtime.c','gpu_canvas.cpp','d3d11_video.cpp','startup_trace.cpp','session.cpp','saturn_desktop.cpp','vdp1_gpu.c','bus_gpu.c','vdp2_geometry.c'}
        flags=['-std=c++20' if source.suffix=='.cpp' else '-std=gnu11',*common,*extra,*(['-DALPHA_SATURN_D3D11','-DALPHA_SATURN_GPU_DIAGNOSTIC','-DALPHA_LOG_BUILD="'+log_label+'"','-DALPHA_SATURN_DIAGNOSTIC_LABEL="'+label+'"'] if source.name in gpu_names else [])]
        if a.disc_edition and source.name in {'runtime.c','saturn_desktop.cpp'}:
            flags+=['-DALPHA_SATURN_REFERENCE_SOUND','-DALPHA_SATURN_DISC_EDITION']
        if source.name=='d3d11_video.cpp':flags+=['-DALPHA_GPU_SELFTEST_REVISION="'+hashlib.sha256((sha(ROOT/'src/saturn/d3d11_selftest.cpp')+sha(source)).encode()).hexdigest()+'"']
        def inputs():
            return dependencies(source,dep if dep.exists() else None)
        def signature():
            h=hashlib.sha256(compiler_ids[compiler]+repr(flags).encode())
            for path in inputs():
                h.update(str(path).encode());h.update(bytes.fromhex(sha(path)) if path.is_file() else b'MISSING')
            return 'content-v1:'+h.hexdigest()
        def record(kind):
            nonlocal reused,migrated,rebuilt
            row=dict(compiler=compiler,flags=flags,inputs=[dict(path=str(p),sha256=sha(p)) for p in sorted(inputs())])
            with counts_lock:
                input_records[obj.relative_to(a.work).as_posix()]=row
                if kind=='reused':reused+=1
                elif kind=='migrated':migrated+=1
                else:rebuilt+=1
            return obj
        digest=signature()
        if obj.exists() and dep.exists() and stamp.exists() and stamp.read_text()==digest and reusable_object(obj,digest):
            return record('reused')
        before=file_records([p for p in inputs() if p.is_file()])
        run=subprocess.run([compiler,*flags,'-MMD','-MF',str(dep),'-c',str(source),'-o',str(obj)],capture_output=True,text=True)
        if run.returncode:raise RuntimeError(str(source)+'\n'+run.stdout+run.stderr)
        digest=signature();record_object(obj,digest,source,dep,before);stamp.write_text(digest)
        return record('rebuilt')
    objects=[]
    with concurrent.futures.ThreadPoolExecutor(max_workers=max(1,min(a.jobs,4))) as pool:
        futures=[pool.submit(compile_one,t) for t in tasks]
        for n,f in enumerate(futures,1):
            objects.append(f.result())
            if n%32==0:print(f'Windows Saturn objects {n}/{len(futures)}',flush=True)
    if a.preflight:print(f'Windows platform, host and native CPU helper preflight passed; reused={reused}, migrated={migrated}, rebuilt={rebuilt}.');return
    (a.work/'BUILD_INPUTS.json').write_text(json.dumps(dict(source_root=str(ROOT),compiler_version=version,objects=input_records),indent=2)+'\n')
    exe=a.work/'AlphaSaturn.exe';response=a.work/'link.rsp'
    # Driver response syntax uses escaped quotes, independent of shell quoting.
    args=[*map(str,objects),str(vendor/'lib/libSDL3.dll.a'),str(vendor/'lib/libsodium.a'),'-static','-Wl,--gc-sections','-Wl,--no-insert-timestamp','-Wl,--subsystem,windows','-Wl,-e,mainCRTStartup','-ldbghelp','-Wl,--stack,8388608','-ld3d11','-ldxgi','-ld3dcompiler_47','-lws2_32','-lbcrypt','-ladvapi32','-lm','-o',str(exe)]
    response.write_text('\n'.join('"'+v.replace('\\','\\\\').replace('"','\\"')+'"' for v in args)+'\n')
    subprocess.run([cxx,'@'+str(response)],check=True)
    record_link(exe,cxx,[cxx,*args],objects,[vendor/'lib/libSDL3.dll.a',vendor/'lib/libsodium.a',response])
    verify_link(exe)
    shutil.copyfile(vendor/'bin/SDL3.dll',a.work/'SDL3.dll')
    nm=a.compiler.parent/'llvm-nm';symbols=subprocess.check_output([str(nm),str(exe)],text=True).split()
    if any(s in symbols for s in ['bios_rom_load','bios_reset_vector','bios_hle_install','bios_hle_call','sh2_decode','sh2_step_impl','decode_cached','alpha_sound_semantics','vdp2_render','alpha_saturn_canvas_composite','alpha_saturn_canvas_raster','alpha_saturn_canvas_hud_raster','alpha_saturn_frame','alpha_saturn_source_frame']):raise RuntimeError('Firmware or generic CPU decoder linked into Windows desktop')
    if a.cpu_backend=='mednafen':
        if any(s.startswith('alpha_i_') for s in symbols):raise RuntimeError('Old main-CPU AOT body linked into Mednafen build')
        if not any('SH7095' in s for s in symbols):raise RuntimeError('Mednafen CPU missing from player')
    if a.disc_edition and any(re.match(r'alpha_(?:sound_(?:compiled_|[0-9a-f]{6}_)|i_)', s) for s in symbols):
        raise RuntimeError('Game-specific translated CPU code linked into the disc edition')
    if any('hlsl_compose' in s or 'alpha_bitmap_reference' in s for s in symbols):raise RuntimeError('Developer CPU shader/compositor test linked into player')
    readobj=a.compiler.parent/'llvm-readobj';metadata=subprocess.check_output([str(readobj),'--file-headers','--coff-imports',str(exe)],text=True)
    (ROOT/'evidence/saturn_windows_pe.txt').write_text(metadata)
    if 'IMAGE_SUBSYSTEM_WINDOWS_GUI' not in metadata:raise RuntimeError('Windows console subsystem was not hidden')
    report=dict(binary=str(exe),bytes=exe.stat().st_size,sha256=sha(exe),windows_x64=True,gui_subsystem=True,
        strict_native_cpus=a.cpu_backend=='aot',generic_cpu_decoder_absent=a.cpu_backend=='aot',firmware_required=False,firmware_loader_absent=True,objects=len(objects),compiler=version.splitlines()[0],
        direct3d11_hardware_required=True,cpu_rasterizer_absent=True,software_gpu_fallback=False,runtime_tested=False,retail_validation_complete=False,reused_objects=reused,migrated_verified_objects=migrated,rebuilt_objects=rebuilt,
        content_bound_objects_and_link=True,timestamps_authorize_reuse=False,cpu_backend=a.cpu_backend,cpu_translation_granularity='Mednafen 1.32.1 SH7095 interpreter' if a.cpu_backend=='mednafen' else 'Individual instructions compiled ahead of time',machine_state_emulation_retained=True,function_level_native_rewrite_complete=False)
    report.update(disc_edition=a.disc_edition,sound_backend='MC68000 runtime' if a.disc_edition else 'native AOT')
    path=ROOT/'evidence'/('saturn_windows_disc_edition_build.json' if a.disc_edition else 'saturn_windows_build.json')
    path.write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
if __name__=='__main__':main()
