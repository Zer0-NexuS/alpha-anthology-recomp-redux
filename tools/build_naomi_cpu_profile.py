#!/usr/bin/env python3
"""Build a native CPU/packet profiler, with graphics explicitly disabled."""
import argparse,subprocess
from pathlib import Path
from build_naomi_check import ROOT,DREAM,RUNTIME,objects,runtime_sources,native_export_sources
from emit_naomi_sound_adapter import generate

def main():
 parser=argparse.ArgumentParser(description=__doc__);parser.add_argument('--source',type=Path,default=ROOT/'tests/naomi_cpu_profile.cpp');parser.add_argument('--session-source',type=Path,default=ROOT/'src/naomi/session.cpp');parser.add_argument('--output',type=Path,default=ROOT/'build/naomi_perf/cpu-profile');parser.add_argument('--without-literal-exports',action='store_true',help='Private pre-fix regression baseline only');args=parser.parse_args()
 work=ROOT/'build/naomi_native_services';include=[RUNTIME/'include',ROOT/'src/naomi'];sound=generate(True);render=DREAM/'render'
 sources=[ROOT/'cache/aot/naomi_native_services/upper_native_services.cpp',ROOT/'cache/aot/naomi_native_services/native_services.cpp',ROOT/'cache/aot/naomi_native_services/aux_native.cpp',ROOT/'cache/aot/naomi_native_services/vectors_native.cpp',*native_export_sources(not args.without_literal_exports),*runtime_sources(),RUNTIME/'src/aica/aica.cpp',RUNTIME/'src/aica/mixer.cpp']
 obj=objects('g++',sources,include,work/'objects',['-DALPHA_NAOMI_NATIVE_SERVICES=1'])
 obj+=objects('g++',[RUNTIME/'src/aica/arm7.cpp'],include,work/'objects',['-DALPHA_NAOMI_NATIVE_SERVICES=1','-DDREAM_ARM7_NATIVE_ONLY=1'])
 src=[args.source.resolve(),args.session_source.resolve(),ROOT/'src/naomi/vmu_policy.cpp',ROOT/'src/naomi/draw_packet.cpp',sound/'sound_drivers.cpp',*[render/'src'/s for s in ['display_list.cpp','background.cpp','framebuffer.cpp']]]
 inc=[*include,render/'include',sound,ROOT/'third_party/RecompHostKit/vendor/windows/include']
 obj+=objects('g++',src,inc,ROOT/'build/naomi_perf/objects',[])
 exe=args.output.resolve();exe.parent.mkdir(parents=True,exist_ok=True);subprocess.run(['g++','-no-pie',*map(str,obj),'-l:libsodium.so.23','-pthread','-lrt','-o',str(exe)],check=True);print(exe)
if __name__=='__main__':main()
