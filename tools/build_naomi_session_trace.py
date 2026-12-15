#!/usr/bin/env python3
"""Private missing-callback trace: original ISA fallback is never linked into the player."""
import subprocess
from pathlib import Path
from build_naomi_check import ROOT,DREAM,RUNTIME,TRANSLATOR,objects,runtime_sources
from emit_naomi_sound_adapter import generate

def main():
    work=ROOT/'build/naomi_session_trace';work.mkdir(exist_ok=True)
    text=(ROOT/'src/naomi/session.cpp').read_text()
    text=text.replace('#include "../','#include "'+str(ROOT/'src')+'/')
    text='#include "dream/runtime/devinterp/interpreter.h"\n#include <set>\n'+text
    old='void on_untranslated(dream::sh4::Ctx& c,dream::Memory&,std::uint32_t target)override{\n        char error[160];std::snprintf(error,sizeof(error),"Uncompiled NAOMI target %08X from %08X",target,c.pc);throw std::runtime_error(error);\n    }'
    new='std::set<std::uint32_t> observed;\n    void observe(dream::Memory& m,std::uint32_t from,std::uint32_t target){\n        auto physical=target&0x1fffffffu;if(physical<0x0c021000u||physical+128>0x0c421000u||!observed.insert(physical).second)return;\n        std::fprintf(stderr,"TRACE_TARGET from=%08x target=%08x bytes=",from,target);for(unsigned i=0;i<128;++i)std::fprintf(stderr,"%02x",m.read8(target+i));std::fputc(\'\\n\',stderr);\n    }\n    void on_untranslated(dream::sh4::Ctx& c,dream::Memory& m,std::uint32_t target)override{\n        observe(m,c.pc,target);dream::devinterp::Options options;options.call_translated=true;options.max_instructions=10000000;\n        options.on_indirect=[&](auto from,auto to){observe(m,from,to);};c.pc=target;dream::devinterp::Stats stats;\n        auto stop=dream::devinterp::run(c,m,c.pr,options,&stats);std::fprintf(stderr,"TRACE_FALLBACK instructions=%llu target=%08x\\n",(unsigned long long)stats.instructions,target);\n        if(stop!=dream::devinterp::Stop::Returned)throw std::runtime_error("Private callback trace did not return");\n    }'
    if text.count(old)!=1:raise ValueError('Trace hook anchor changed')
    text=text.replace(old,new).replace('NAOMI_NATIVE bios_file','NAOMI_PRIVATE_TRACE bios_file').replace('cpu=static-native decoder_fallback=false','cpu=compiled-with-private-trace decoder_fallback=developer-only')
    source=work/'session_trace.cpp';source.write_text(text)
    include=[RUNTIME/'include',ROOT/'src/naomi'];sound=generate(True);render=DREAM/'render';sdk=Path('/tmp/alpha-naomi-graphics/sysroot')
    sources=[ROOT/'cache/aot/naomi_native_services/upper_native_services.cpp',ROOT/'cache/aot/naomi_native_services/native_services.cpp',ROOT/'cache/aot/naomi_aux/aux.cpp',ROOT/'cache/aot/naomi_vectors/vectors.cpp',*runtime_sources(),RUNTIME/'src/aica/aica.cpp',RUNTIME/'src/aica/mixer.cpp']
    obj=objects('g++',sources,include,ROOT/'build/naomi_native_services/objects',['-DALPHA_NAOMI_NATIVE_SERVICES=1'])
    obj+=objects('g++',[RUNTIME/'src/aica/arm7.cpp'],include,ROOT/'build/naomi_native_services/objects',['-DALPHA_NAOMI_NATIVE_SERVICES=1','-DDREAM_ARM7_NATIVE_ONLY=1'])
    src=[ROOT/'tests/naomi_session_replay.cpp',ROOT/'src/naomi/draw_packet.cpp',sound/'sound_drivers.cpp',*[render/'src'/s for s in ['display_list.cpp','background.cpp','framebuffer.cpp','vk/context.cpp']]]
    inc=[*include,render/'include',sound,sdk/'usr/include',ROOT/'third_party/RecompHostKit/vendor/windows/include']
    obj+=objects('g++',src,inc,ROOT/'build/naomi_session_replay/objects',[])
    obj+=objects('g++',[source,RUNTIME/'src/devinterp/interpreter.cpp',TRANSLATOR/'src/sh4/decoder.cpp'],[*inc,TRANSLATOR/'include'],work/'objects',[])
    exe=work/'session-trace';subprocess.run(['g++',*map(str,obj),'-l:libvulkan.so.1','-l:libsodium.so.23','-pthread','-o',str(exe)],check=True);print(exe)
if __name__=='__main__':main()
