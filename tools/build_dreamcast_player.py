#!/usr/bin/env python3
"""Build the Windows x64 Dreamcast player from static native code and D3D11 kernels.

No BIOS image, sound handoff, interpreter or Vulkan renderer is a player input.
The service adapter is generated/audited separately in the tracing workflow.
"""
import argparse,hashlib,json,re,subprocess
from pathlib import Path
from build_naomi_check import ROOT,DREAM,RUNTIME,objects,runtime_sources
from generate_dreamcast_english_resources import generate as generate_english
from generate_dreamcast_sound import generate as generate_sound
from generate_dreamcast_ending_registry import generate as generate_endings

def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--compiler',required=True);p.add_argument('--work',type=Path,default=ROOT/'build/dreamcast_windows');a=p.parse_args();work=a.work.resolve();work.mkdir(parents=True,exist_ok=True)
    sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
    subprocess.run(['python3',str(ROOT/'tools/precompile_naomi_shaders.py'),'--check'],check=True)
    english=generate_english();sound=generate_sound();endings=generate_endings();vendor=ROOT/'third_party/RecompHostKit/vendor/windows';render=DREAM/'render'
    sources=[ROOT/'src/dreamcast_desktop.cpp',ROOT/'src/dreamcast/session.cpp',ROOT/'src/dreamcast/language_resources.cpp',ROOT/'src/dreamcast/ending_modules.cpp',ROOT/'cache/aot/dreamcast_endings/ending_registry.cpp',ROOT/'src/naomi/draw_packet.cpp',ROOT/'src/naomi/d3d11_video.cpp',ROOT/'src/presentation_options.cpp',
        *[ROOT/'third_party/RecompHostKit/src'/s for s in ['input.cpp','menu.cpp','overlay_sdl.cpp']],
        ROOT/'cache/aot/dreamcast_zero3ms/game_native.cpp',ROOT/'cache/aot/dreamcast_zero3ms/vectors_native.cpp',ROOT/'cache/aot/dreamcast_zero3ms/extensions_native.cpp',*sorted((ROOT/'cache/aot/dreamcast_zero3ms').glob('table_*_native.cpp')),*sorted((ROOT/'cache/aot/dreamcast_zero3ms').glob('exports_*_native.cpp')),*sorted((ROOT/'cache/aot/dreamcast_zero3ms').glob('imports_*_native.cpp')),*sorted((ROOT/'cache/aot/dreamcast_zero3ms').glob('extra_*_native.cpp')),*sorted((ROOT/'cache/aot/dreamcast_overlays').glob('*_native.cpp')),ROOT/'cache/aot/dreamcast_overlays/character_registry.cpp',sound/'sound_drivers.cpp',
        *runtime_sources(),*[RUNTIME/'src/aica'/s for s in ['aica.cpp','mixer.cpp','arm7.cpp']],*[RUNTIME/'src/hle'/s for s in ['bios.cpp','flash.cpp']],RUNTIME/'src/gdrom/disc.cpp',
        *[render/'src'/s for s in ['display_list.cpp','background.cpp','framebuffer.cpp']]]
    include=[vendor/'include',ROOT/'third_party/RecompHostKit/include',RUNTIME/'include',render/'include',ROOT/'src/naomi',ROOT/'src/dreamcast',english,sound,ROOT/'third_party/libchdr/include']
    flags=['-DSODIUM_STATIC','-DDREAM_ARM7_NATIVE_ONLY=1','-ffunction-sections','-fdata-sections','-g0','-Werror=invalid-noreturn']
    compiled=objects(a.compiler,sources,include,work/'objects',flags,jobs=4)
    ending_store=work/'ending_objects'
    if not ending_store.exists():
        external=Path('/tmp/alpha-dreamcast-ending-objects');external.mkdir(parents=True,exist_ok=True);ending_store.symlink_to(external,target_is_directory=True)
    compiled+=objects(a.compiler,endings,include,ending_store,flags,jobs=4)
    sources+=endings
    chdr=ROOT/'third_party/libchdr';cc=str(Path(a.compiler).with_name('x86_64-w64-mingw32-clang'))
    cfiles=[*sorted((chdr/'src').glob('*.c')),chdr/'deps/lzma-25.01/src/LzmaDec.c',chdr/'deps/miniz-3.1.1/miniz.c',chdr/'deps/zstd-1.5.7/zstddeclib.c']
    for source in cfiles:
        obj=work/'chd'/(source.stem+'.o');obj.parent.mkdir(parents=True,exist_ok=True)
        command=[cc,'-std=gnu11','-O2','-ffunction-sections','-fdata-sections','-D_FILE_OFFSET_BITS=64','-I'+str(chdr/'include'),'-I'+str(chdr/'deps/lzma-25.01/include')]
        signature=hashlib.sha256((repr(command)+sha(source)).encode()).hexdigest();stamp=obj.with_suffix('.sha256')
        if not obj.exists()or not stamp.exists()or stamp.read_text()!=signature:
            subprocess.run([*command,'-c',str(source),'-o',str(obj)],check=True);stamp.write_text(signature)
        compiled.append(obj)
    exe=work/'AlphaDreamcast.exe';pending=Path('/tmp/alpha-dreamcast-final/AlphaDreamcast.partial.exe');pending.parent.mkdir(parents=True,exist_ok=True)
    subprocess.run([a.compiler,*map(str,compiled),str(vendor/'lib/libSDL3.dll.a'),str(vendor/'lib/libsodium.a'),'-static','-mwindows','-Wl,--gc-sections','-Wl,--stack,8388608','-lws2_32','-lbcrypt','-ladvapi32','-ld3d11','-ldxgi','-o',str(pending)],check=True)
    nm=Path(a.compiler).parent/'llvm-nm';symbols=subprocess.check_output([str(nm),'--defined-only','--demangle',str(pending)],text=True)
    prohibited=[r'dream::devinterp::',r'dream::sh4::decode\(',r'Arm7::step\(',r'Arm7::fetch\(',r'Arm7::execute\(',r'decode_texture\(',r'unpack_palette\(',r'decode_framebuffer\(',r'encode_framebuffer\(',r'bios_driver\(',r'dream::render::vk::']
    found=[pattern for pattern in prohibited if re.search(pattern,symbols)]
    if found:raise ValueError('Prohibited runtime decoder/reference rendering symbols: '+repr(found))
    final=pending.with_name('AlphaDreamcast.exe');pending.replace(final)
    if exe.exists()or exe.is_symlink():exe.unlink()
    exe.symlink_to(final)
    report=dict(passed=True,executable=str(exe),sha256=sha(exe),bytes=exe.stat().st_size,translation_units=len(sources),linked_objects=[dict(path=str(p.relative_to(ROOT)),sha256=sha(p))for p in compiled],platform='Windows x64',gpu='Direct3D11 hardware required',cpu='statically compiled native SH4 and game ARM code',bios_file_required=False,original_sound_fixture_required=False,interpreter_fallback=False,cpu_texture_decoder=False,cpu_pixel_rasterizer=False,application_roles=4,target_hz=60.0,default_filter='SHARP BILINEAR',digital_vmu=True,dreamcast_memory_profile="16MiB RAM / 8MiB VRAM / 2MiB ARAM",windows_execution_verified=False)
    (ROOT/'evidence/dreamcast_windows_build.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
if __name__=='__main__':main()
