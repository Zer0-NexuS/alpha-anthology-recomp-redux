#!/usr/bin/env python3
"""Build the strict-native Dreamcast session's private acceptance host."""
import subprocess,json,hashlib,re
from pathlib import Path
from build_naomi_check import ROOT,DREAM,RUNTIME,objects,runtime_sources
from generate_dreamcast_english_resources import generate as generate_english
from generate_dreamcast_ending_registry import generate as generate_endings
from generate_dreamcast_sound import generate
def inputs():
 english=generate_english();sound=generate();endings=generate_endings();render=DREAM/'render';sdk=Path('/tmp/alpha-naomi-graphics/sysroot')
 sources=[ROOT/'tests/dreamcast_session_replay.cpp',ROOT/'src/dreamcast/session.cpp',ROOT/'src/dreamcast/language_resources.cpp',ROOT/'src/dreamcast/ending_modules.cpp',ROOT/'cache/aot/dreamcast_endings/ending_registry.cpp',*endings,ROOT/'src/naomi/draw_packet.cpp',ROOT/'cache/aot/dreamcast_zero3ms/game_native.cpp',ROOT/'cache/aot/dreamcast_zero3ms/vectors_native.cpp',ROOT/'cache/aot/dreamcast_zero3ms/extensions_native.cpp',*sorted((ROOT/'cache/aot/dreamcast_zero3ms').glob('table_*_native.cpp')),*sorted((ROOT/'cache/aot/dreamcast_zero3ms').glob('exports_*_native.cpp')),*sorted((ROOT/'cache/aot/dreamcast_zero3ms').glob('imports_*_native.cpp')),*sorted((ROOT/'cache/aot/dreamcast_zero3ms').glob('extra_*_native.cpp')),*sorted((ROOT/'cache/aot/dreamcast_overlays').glob('*_native.cpp')),ROOT/'cache/aot/dreamcast_overlays/character_registry.cpp',sound/'sound_drivers.cpp',*runtime_sources(),*[RUNTIME/'src/aica'/s for s in ['aica.cpp','arm7.cpp','mixer.cpp']],*[RUNTIME/'src/hle'/s for s in ['bios.cpp','flash.cpp']],RUNTIME/'src/gdrom/disc.cpp',*[render/'src'/s for s in ['display_list.cpp','background.cpp','framebuffer.cpp','vk/context.cpp']]]
 include=[RUNTIME/'include',render/'include',ROOT/'src/naomi',ROOT/'src/dreamcast',english,sound,sdk/'usr/include',ROOT/'third_party/RecompHostKit/vendor/windows/include',ROOT/'third_party/libchdr/include']
 return sources,include
def main():
 work=ROOT/'build/dreamcast_session_replay';sources,include=inputs()
 compiled=objects('g++',sources,include,work/'objects',['-DDREAM_ARM7_NATIVE_ONLY=1'])
 exe=work/'session-replay';pending=work/'session-replay.partial';subprocess.run(['g++',*map(str,compiled),'-L'+str(ROOT/'build/tools'),'-lalpha_chd','-Wl,-rpath,'+str(ROOT/'build/tools'),'-l:libvulkan.so.1','-l:libsodium.so.23','-pthread','-o',str(pending)],check=True);pending.replace(exe)
 sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest();symbols=subprocess.check_output(['nm','-C','--defined-only',str(exe)],text=True)
 if re.search(r'dream::devinterp::|dream::sh4::decode\(|Arm7::(?:step|fetch|execute)\(',symbols):raise ValueError('Runtime CPU decoder found in strict native integration host')
 (work/'build.json').write_text(json.dumps(dict(executable_sha256=sha(exe),private_reference_host=True,windows_execution=False,cpu_decoder_absent=True,objects=[dict(source=str(s.relative_to(ROOT))if s.is_relative_to(ROOT)else str(s),path=str(p.relative_to(ROOT)),sha256=sha(p))for s,p in zip(sources,compiled)]),indent=2)+'\n');print(exe)
if __name__=='__main__':main()
