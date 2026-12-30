#!/usr/bin/env python3
"""Incrementally compile the bounded original MAX C corpus and strict probe."""
import argparse
from concurrent.futures import ThreadPoolExecutor, as_completed
import hashlib
import json
from pathlib import Path
import shlex
import struct
import subprocess
from build_cache_guard import compiler_identity,reusable_object,record_object,record_link,file_records,dependencies

ROOT=Path(__file__).resolve().parents[1]

def main():
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--compiler',default='cc')
    ap.add_argument('--work',type=Path,default=ROOT/'build/max_native')
    ap.add_argument('--jobs',type=int,default=2)
    ap.add_argument('--runtime',type=Path,default=ROOT/'build/psp_native_sdk/libpsprecomp.a')
    ap.add_argument('--windows',action='store_true',help='Link a Windows x64 strict probe with a matching cross-built SDK')
    ap.add_argument('--desktop',action='store_true',help='Build the native SDL/HostKit MAX desktop host')
    ap.add_argument('--native-layout',action='store_true',help='Adapt the pinned native geometry sources for 512x224 development')
    ap.add_argument('--audio-reference',action='store_true',help='Developer-only production SDL audio capture; never a player')
    ap.add_argument('--vendor',type=Path,default=ROOT/'third_party/RecompHostKit/vendor/windows')
    ap.add_argument('--sdl-library',type=Path)
    ap.add_argument('--sodium-library',type=Path)
    args=ap.parse_args()
    work=args.work.resolve(); work.mkdir(parents=True,exist_ok=True)
    corpus=ROOT/'cache/aot/max'
    includes=ROOT/'third_party/psprecomp/include'
    flags=['-std=gnu11','-O1','-g0','-ffunction-sections','-fdata-sections',
           '-DPSPRECOMP_TRACE','-DPSPRECOMP_REAL_THREADS=1',
           '-I'+str(includes),'-I'+str(corpus)]
    compiler_version=subprocess.check_output([args.compiler,'--version'])
    common=hashlib.sha256(json.dumps([args.compiler,flags]).encode()+compiler_version)
    sources=[*sorted(corpus.glob('*.c')),ROOT/'src/max_psp_firmware.c',ROOT/'src/max_psp_network.c',ROOT/'src/max_video_output.c',ROOT/'src/max_psp_font.cpp',ROOT/'src/max_psp_savedata.cpp',ROOT/'src/max_psp_atrac.cpp',ROOT/'third_party/ppsspp-font/PGF.cpp',*sorted((ROOT/'third_party/atrac-standalone').glob('*.cpp')),ROOT/'tests/max_boot.c']
    sources.append(ROOT/'third_party/psprecomp/src/hle/iofilemgr.c')
    from generate_max_sas import generate as generate_sas
    sas_sources=generate_sas(ROOT/'cache/max/native_audio');sources+=sas_sources
    audio_sources=[]
    if args.audio_reference:
        if args.desktop or args.windows or not args.sdl_library:raise ValueError('Audio reference requires the local developer probe and an SDL library')
        audio_sources=[ROOT/'src/max_audio_output.cpp',ROOT/'tests/max_audio_reference.cpp'];sources+=audio_sources
    if not args.desktop:sources += [ROOT/'tests/max_gpu_capture.cpp',ROOT/'tests/max_wide_reference.cpp',ROOT/'src/max/graphics_bridge.cpp']
    native_sources=[]
    if args.native_layout:
        from generate_max_native_layout import generate
        native=generate(ROOT/'cache/max/native_layout')
        replaced={Path(r['original']):Path(r['derived']) for r in native['aot_sources']}
        sources=[replaced.get(s,s) for s in sources]
        native_sources=list(map(Path,native['native_sources']));sources+=native_sources
    desktop_sources=[]
    if args.desktop:
        if not args.windows:raise ValueError('The player GPU host targets Windows x64; use the native developer probe for reference checks')
        if not args.sdl_library or not args.sodium_library:raise ValueError('Provide the SDL3 and libsodium libraries')
        sources.remove(ROOT/'tests/max_boot.c')
        desktop_sources=[ROOT/'src/max_desktop.cpp',ROOT/'src/max_audio_output.cpp',ROOT/'src/presentation_options.cpp',ROOT/'src/max/d3d11_renderer.cpp',ROOT/'src/max/graphics_bridge.cpp',
            *(ROOT/'third_party/RecompHostKit/src'/name for name in ['input.cpp','menu.cpp','overlay_sdl.cpp'])]
        sources+=[ROOT/'src/max_runtime.c',*desktop_sources]
        for checker in ['precompile_max_shaders.py','precompile_saturn_shaders.py']:
            subprocess.run(['python3',str(ROOT/'tools'/checker),'--check'],check=True)
    common.update(compiler_identity(args.compiler))
    def compile_one(source):
        # max_boot's object receipt must not share max_boot.build.json with
        # the executable receipt, which would make that receipt depend on itself.
        stem='max_boot_probe' if source==ROOT/'tests/max_boot.c' else source.stem
        obj=work/(stem+'.o'); tag=obj.with_suffix('.sha256');depfile=obj.with_suffix('.d')
        source_flags=['-std=c++20' if source.suffix=='.cpp' and flag=='-std=gnu11' else flag for flag in flags]
        # This unit only registers the generated function table. Optimizing its
        # large straight-line initializer wastes compiler memory; keep every
        # translated gameplay instruction unit at the normal optimization level.
        if source.name=='max_register.c':
            source_flags=['-O0' if flag=='-O1' else flag for flag in source_flags]
        if source in native_sources:source_flags+=['-ffp-contract=off','-I'+str(ROOT/'src'),'-I'+str(ROOT/'src/max'),'-I'+str(source.parent)]
        if source in sas_sources:source_flags+=['-I'+str(ROOT/'src')]
        if args.native_layout and source in [ROOT/'tests/max_boot.c',ROOT/'tests/max_wide_reference.cpp',ROOT/'src/max_desktop.cpp',ROOT/'src/max_runtime.c',ROOT/'src/max/graphics_bridge.cpp']:source_flags+=['-DALPHA_MAX_NATIVE_LAYOUT=1']
        if args.native_layout and source == ROOT/'tests/max_boot.c':source_flags+=['-I'+str(ROOT/'cache/max/native_layout')]
        if args.audio_reference and source in [ROOT/'tests/max_boot.c',*audio_sources]:source_flags+=['-DALPHA_MAX_AUDIO_REFERENCE=1','-I'+str(ROOT/'cache/validation-sdk/include')]
        if source in desktop_sources:source_flags+=['-DSODIUM_STATIC','-I'+str(args.vendor/'include'),'-I'+str(ROOT/'third_party/RecompHostKit/include')]
        def digest_dependencies():
            dependencies=[source]
            if depfile.exists():
                body=depfile.read_text().replace('\\\n',' ').split(':',1)[1]
                dependencies+=list(map(Path,shlex.split(body)))
            else:dependencies+=list(includes.rglob('*.h'))+[corpus/'max_funcs.h',ROOT/'src/max_psp_firmware.h']
            h=common.copy();h.update(repr(source_flags).encode())
            for dep in sorted(set(dependencies)):
                h.update(str(dep).encode());h.update(dep.read_bytes() if dep.exists() else b'MISSING')
            return h.hexdigest()
        digest=digest_dependencies()
        if obj.exists() and tag.exists() and tag.read_text()==digest and reusable_object(obj,digest):return obj,False
        before=file_records(dependencies(source,depfile if depfile.exists()else None))
        result=subprocess.run([args.compiler,*source_flags,'-MMD','-MF',str(depfile),'-c',str(source),'-o',str(obj)],
            stdout=subprocess.PIPE,stderr=subprocess.STDOUT,text=True)
        if result.returncode:raise RuntimeError(str(source)+'\n'+result.stdout)
        digest=digest_dependencies();record_object(obj,digest,source,depfile,before);tag.write_text(digest)
        return obj,True
    objects=[];rebuilt=0
    with ThreadPoolExecutor(max_workers=args.jobs) as pool:
        futures=[pool.submit(compile_one,source) for source in sources]
        for n,future in enumerate(as_completed(futures),1):
            obj,changed=future.result();objects.append(obj);rebuilt+=changed
            if n%25==0 or n==len(sources):print(f'MAX compiled {n}/{len(sources)} rebuilt={rebuilt}',flush=True)
    name='AlphaMax' if args.desktop else 'max_boot'
    exe=work/(name+('.exe' if args.windows else ''))
    runtime=args.runtime.resolve()
    platform_libs=['-lc++','-lwinmm','-lxinput9_1_0'] if args.windows else ['-pthread','-lm','-lstdc++']
    if args.audio_reference:platform_libs += [str(args.sdl_library.resolve()),'-Wl,-rpath,'+str(args.sdl_library.resolve().parent)]
    if args.desktop:
        platform_libs=[str(args.sdl_library.resolve()),str(args.sodium_library.resolve()),*platform_libs]
        if args.windows:platform_libs+=['-mwindows','-static','-Wl,--no-insert-timestamp','-lws2_32','-lbcrypt','-ladvapi32','-ld3d11','-ldxgi']
        else:platform_libs+=['-Wl,-rpath,'+str(args.sdl_library.resolve().parent)]
    command=[args.compiler,*map(str,sorted(objects)),str(runtime),*platform_libs,
        '-Wl,--gc-sections','-Wl,--wrap=psp_unimplemented','-Wl,--wrap=psp_syscall',
        '-Wl,--wrap=psp_hle_call','-Wl,--wrap=psp_trace_enter','-o',str(exe)]
    record_link(exe,args.compiler,command,sorted(objects),[runtime,*([args.sdl_library.resolve(),args.sodium_library.resolve()]if args.desktop else [])])
    if args.desktop and args.windows:
        data=exe.read_bytes();pe=struct.unpack_from('<I',data,0x3c)[0]
        if data[:2]!=b'MZ' or data[pe:pe+6]!=b'PE\0\0d\x86' or struct.unpack_from('<H',data,pe+24+68)[0]!=2:
            raise ValueError('MAX player must be Windows x64 GUI subsystem, without a console window')
    if args.desktop:
        nm=Path(args.compiler).parent/'llvm-nm'
        symbols=subprocess.check_output([str(nm),'--defined-only',str(exe)],text=True)
        forbidden=['psp_render_software','psp_tex_fetch','sw_draw','sw_tri','sw_sprite']
        found=[name for name in forbidden if any(line.split()[-1]==name for line in symbols.splitlines() if line.split())]
        if found:raise ValueError('The player requires a --gpu-only PSP SDK; software symbols remain: '+', '.join(found))
    print(json.dumps(dict(executable=str(exe),translation_units=len(sources),rebuilt=rebuilt,
        sha256=hashlib.file_digest(exe.open('rb'),'sha256').hexdigest())))

if __name__=='__main__':main()
