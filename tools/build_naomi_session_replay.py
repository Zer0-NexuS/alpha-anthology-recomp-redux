#!/usr/bin/env python3
"""Build the production NAOMI session's private shader-replay acceptance host."""
import subprocess
from pathlib import Path
from build_naomi_check import ROOT,DREAM,RUNTIME,objects,runtime_sources,native_export_sources
from emit_naomi_sound_adapter import generate

def main():
    work=ROOT/'build/naomi_native_services';include=[RUNTIME/'include',ROOT/'src/naomi'];sound=generate(True);render=DREAM/'render';sdk=Path('/tmp/alpha-naomi-graphics/sysroot')
    # Identical AOT inputs/flags reuse the strict cold-boot diagnostic cache.
    sources=[ROOT/'cache/aot/naomi_native_services/upper_native_services.cpp',ROOT/'cache/aot/naomi_native_services/native_services.cpp',ROOT/'cache/aot/naomi_native_services/aux_native.cpp',ROOT/'cache/aot/naomi_native_services/vectors_native.cpp',*native_export_sources(),*runtime_sources(),RUNTIME/'src/aica/aica.cpp',RUNTIME/'src/aica/mixer.cpp']
    obj=objects('g++',sources,include,work/'objects',['-DALPHA_NAOMI_NATIVE_SERVICES=1'])
    obj+=objects('g++',[RUNTIME/'src/aica/arm7.cpp'],include,work/'objects',['-DALPHA_NAOMI_NATIVE_SERVICES=1','-DDREAM_ARM7_NATIVE_ONLY=1'])
    src=[ROOT/'tests/naomi_session_replay.cpp',ROOT/'src/naomi/session.cpp',ROOT/'src/naomi/vmu_policy.cpp',ROOT/'src/naomi/draw_packet.cpp',sound/'sound_drivers.cpp',*[render/'src'/s for s in ['display_list.cpp','background.cpp','framebuffer.cpp','vk/context.cpp']]]
    inc=[*include,render/'include',sound,sdk/'usr/include',ROOT/'third_party/RecompHostKit/vendor/windows/include']
    obj+=objects('g++',src,inc,ROOT/'build/naomi_session_replay/objects',[])
    exe=ROOT/'build/naomi_session_replay/session-replay';pending=exe.with_suffix('.partial');subprocess.run(['g++',*map(str,obj),'-l:libvulkan.so.1','-l:libsodium.so.23','-pthread','-o',str(pending)],check=True);pending.replace(exe)
    subprocess.run([str(sdk/'usr/bin/glslc'),'-x','hlsl','-fshader-stage=compute','-fentry-point=main','-fresource-set-binding','t0','0','4','u0','0','5','b0','0','7',str(ROOT/'src/naomi/shaders/encode.hlsl'),'-o',str(ROOT/'build/naomi_recovery/encode.spv')],check=True)
    print(exe,flush=True)
if __name__=='__main__':main()
