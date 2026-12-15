#!/usr/bin/env python3
"""Build the Windows x64 NAOMI player from static native code and D3D11 kernels.

No BIOS image, sound handoff, interpreter or Vulkan renderer is a player input.
The service adapter is generated/audited separately in the tracing workflow.
"""
import argparse,hashlib,json,re,subprocess
from pathlib import Path
from build_naomi_check import ROOT,DREAM,RUNTIME,objects,runtime_sources,native_export_sources
from emit_naomi_sound_adapter import generate as generate_sound

def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--compiler',required=True);p.add_argument('--work',type=Path,default=ROOT/'build/naomi_windows');a=p.parse_args();work=a.work.resolve();work.mkdir(parents=True,exist_ok=True)
    sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
    native=ROOT/'cache/aot/naomi_native_services';record=json.loads((native/'native_services.json').read_text())
    for name,digest in record['generated_sha256'].items():
        if sha(native/name)!=digest:raise ValueError('Audited native service adapter changed: '+name)
    if sha(ROOT/'cache/aot/naomi/upper.cpp')!=record['game_translation_sha256']:raise ValueError('Game translation changed; regenerate/audit the native service binding')
    subprocess.run(['python3',str(ROOT/'tools/precompile_naomi_shaders.py'),'--check'],check=True)
    exports=native_export_sources()
    sound=generate_sound(True);vendor=ROOT/'third_party/RecompHostKit/vendor/windows';render=DREAM/'render'
    sources=[ROOT/'src/naomi_desktop.cpp',ROOT/'src/naomi/session.cpp',ROOT/'src/naomi/vmu_policy.cpp',ROOT/'src/naomi/draw_packet.cpp',ROOT/'src/naomi/d3d11_video.cpp',ROOT/'src/presentation_options.cpp',
        *[ROOT/'third_party/RecompHostKit/src'/s for s in ['input.cpp','menu.cpp','overlay_sdl.cpp']],
        native/'upper_native_services.cpp',native/'native_services.cpp',ROOT/'cache/aot/naomi_native_services/aux_native.cpp',ROOT/'cache/aot/naomi_native_services/vectors_native.cpp',*exports,sound/'sound_drivers.cpp',
        *runtime_sources(),*[RUNTIME/'src/aica'/s for s in ['aica.cpp','mixer.cpp','arm7.cpp']],
        *[render/'src'/s for s in ['display_list.cpp','background.cpp','framebuffer.cpp']]]
    include=[vendor/'include',ROOT/'third_party/RecompHostKit/include',RUNTIME/'include',render/'include',ROOT/'src/naomi',sound]
    flags=['-DSODIUM_STATIC','-DDREAM_ARM7_NATIVE_ONLY=1','-ffunction-sections','-fdata-sections','-g0','-Werror=invalid-noreturn']
    compiled=objects(a.compiler,sources,include,work/'objects',flags)
    exe=work/'AlphaNaomi.exe';pending=work/'AlphaNaomi.partial.exe'
    subprocess.run([a.compiler,*map(str,compiled),str(vendor/'lib/libSDL3.dll.a'),str(vendor/'lib/libsodium.a'),'-static','-mwindows','-Wl,--gc-sections','-lws2_32','-lbcrypt','-ladvapi32','-ld3d11','-ldxgi','-o',str(pending)],check=True)
    nm=Path(a.compiler).parent/'llvm-nm';symbols=subprocess.check_output([str(nm),'--defined-only','--demangle',str(pending)],text=True)
    prohibited=[r'dream::devinterp::',r'dream::sh4::decode\(',r'Arm7::step\(',r'Arm7::fetch\(',r'Arm7::execute\(',r'decode_texture\(',r'unpack_palette\(',r'decode_framebuffer\(',r'encode_framebuffer\(',r'bios_driver\(',r'dream::render::vk::']
    found=[pattern for pattern in prohibited if re.search(pattern,symbols)]
    if found:raise ValueError('Prohibited runtime decoder/reference rendering symbols: '+repr(found))
    pending.replace(exe)
    report=dict(passed=True,executable=str(exe),sha256=sha(exe),bytes=exe.stat().st_size,translation_units=len(sources),linked_objects=[dict(path=str(p.relative_to(ROOT)),sha256=sha(p))for p in compiled],platform='Windows x64',gpu='Direct3D11 hardware required',cpu='statically compiled native SH4 and game ARM code',bios_file_required=False,original_sound_fixture_required=False,interpreter_fallback=False,cpu_texture_decoder=False,cpu_pixel_rasterizer=False,application_roles=4,target_hz=60.0,default_filter='SHARP BILINEAR',digital_vmu=True,windows_execution_verified=False)
    (ROOT/'evidence/naomi_windows_build.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
if __name__=='__main__':main()
