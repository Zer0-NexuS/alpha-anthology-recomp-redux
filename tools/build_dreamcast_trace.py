#!/usr/bin/env python3
"""Build a private Dreamcast reference trace, with decoders excluded from players."""
import hashlib,json,subprocess,argparse
from pathlib import Path
from build_naomi_check import ROOT,DREAM,RUNTIME,TRANSLATOR,objects,runtime_sources

def main():
 parser=argparse.ArgumentParser();parser.add_argument('--assisted',action='store_true');args=parser.parse_args()
 work=ROOT/'build/dreamcast_trace';work.mkdir(parents=True,exist_ok=True)
 original=(RUNTIME/'boot/boot_main.cpp').read_text()
 text=original.replace('#include <algorithm>','#include <algorithm>\n#include <filesystem>\n#include <set>\n#include <unordered_set>')
 key='            iopt.call_translated = false;'
 assert text.count(key)==1
 text=text.replace(key,key+'''
            std::unordered_set<std::uint32_t> observed;
            iopt.on_indirect=[&](std::uint32_t from,std::uint32_t target){
                auto physical=target&0x1fffffffu;
                if(physical<0x0c000000||physical+128>0x0d000000||!observed.insert(physical).second)return;
                std::fprintf(stderr,"DC_TRACE_TARGET from=%08x target=%08x bytes=",from,target);
                for(unsigned i=0;i<128;++i)std::fprintf(stderr,"%02x",sys.memory.read8(target+i));
                std::fputc('\\n',stderr);
            };
''')
 key='    sys.spg.on_vblank_out = [&] {';assert text.count(key)==1
 text=text.replace(key,key+'''
        if(const char* path=std::getenv("ALPHA_DC_TRACE_DIR")){
            const auto frame=sys.spg.frames();
            if(frame==1||frame==60||frame==300||frame==600||frame==1200||frame==1800){
                std::filesystem::create_directories(path);std::ofstream f(std::filesystem::path(path)/("ram-"+std::to_string(frame)+".bin"),std::ios::binary);f.write(reinterpret_cast<const char*>(sys.memory.ram()),sys.memory.ram_size());
                std::fprintf(stderr,"DC_TRACE_FRAME frame=%llu\\n",(unsigned long long)frame);
            }
        }
''')
 key='    // Maple bus with a standard controller in port A'
 assert text.count(key)==1
 text=text.replace(key,'''    if(const char* destination=std::getenv("ALPHA_DC_CAPTURES")) {
        auto previous=std::move(pvr.on_render);std::set<std::uint64_t> requested;
        if(const char* fields=std::getenv("ALPHA_DC_CAPTURE_FIELDS")){const char* at=fields;while(*at){char* end=nullptr;auto field=std::strtoull(at,&end,10);if(end==at)break;requested.insert(field);at=*end?end+1:end;}}
        pvr.on_render=[&,destination=std::string(destination),previous,requested,last=std::uint64_t(0)](const std::vector<std::uint32_t>& stream)mutable{
            if(previous)previous(stream);
            const auto frame=sys.spg.frames(),checkpoint=frame/600;
            const bool explicitFields=std::getenv("ALPHA_DC_CAPTURE_FIELDS")!=nullptr;bool capture=false;
            if(explicitFields){if(!requested.empty()&&frame>=*requested.begin()){requested.erase(requested.begin());capture=true;}}
            else if(checkpoint&&checkpoint!=last){last=checkpoint;capture=true;}
            if(capture){std::filesystem::create_directories(destination);auto prefix=std::filesystem::path(destination)/("field-"+std::to_string(frame));
                auto write=[&](const char* suffix,const void* data,std::size_t size){std::ofstream f(prefix.string()+suffix,std::ios::binary);f.write(static_cast<const char*>(data),size);};
                write(".ta",stream.data(),stream.size()*4);write(".vram",sys.memory.vram(),sys.memory.vram_size());write(".regs",pvr.reg_block(),8192);
            }
        };
    }
'''+key)
 key='    dream::aica::Aica aica(sys.sched, sys.holly, sys.memory);';assert text.count(key)==1
 text=text.replace(key,key+'''
    struct ArmTrace {std::map<std::uint32_t,std::uint32_t> rows;std::filesystem::path directory;};
    ArmTrace armTrace;armTrace.directory=std::getenv("ALPHA_DC_TRACE_DIR")?std::getenv("ALPHA_DC_TRACE_DIR"):".";
    aica.arm.observe_instructions(+[](void* opaque,std::uint32_t pc,std::uint32_t opcode){auto& t=*static_cast<ArmTrace*>(opaque);auto [it,inserted]=t.rows.emplace(pc,opcode);if(inserted)std::fprintf(stderr,"DC_TRACE_ARM pc=%08x opcode=%08x\\n",pc,opcode);else if(it->second!=opcode)throw std::runtime_error("Mutable Dreamcast ARM instruction");},&armTrace);
    aica.on_arm_release=[&]{std::filesystem::create_directories(armTrace.directory);std::ofstream f(armTrace.directory/"arm-reset.bin",std::ios::binary);f.write(reinterpret_cast<const char*>(sys.memory.aram()),sys.memory.aram_size());};
''')
 start=text.index('        else if (!std::strcmp(argv[i], "--present-mode")')
 end=text.index('        } else if (!std::strcmp(argv[i], "--bindings")',start)
 text=text[:start]+'        else if (!std::strcmp(argv[i], "--present-mode") && i+1<argc) {++i;\n'+text[end:]
 if args.assisted:
  marker='    dream::sh4::GuestFn entry = dream::sh4::find_function(cfg.entry);'
  hooks=r"""
    struct TraceHooks final:dream::sh4::Hooks {
        dream::System& sys;std::unordered_set<std::uint32_t> seen;
        explicit TraceHooks(dream::System& value):sys(value){}
        void observe(std::uint32_t from,std::uint32_t target){auto p=target&0x1fffffffu;if(p<0x0c000000||p+128>0x0d000000||!seen.insert(p).second)return;std::fprintf(stderr,"DC_TRACE_TARGET from=%08x target=%08x bytes=",from,target);for(unsigned i=0;i<128;++i)std::fprintf(stderr,"%02x",sys.memory.read8(target+i));std::fputc('\n',stderr);}
        void on_poll(dream::sh4::Ctx& c,dream::Memory& m)override{sys.on_poll(c,m);}
        void on_trapa(dream::sh4::Ctx& c,dream::Memory& m,std::uint32_t i)override{sys.on_trapa(c,m,i);}
        void on_rte(dream::sh4::Ctx& c,dream::Memory& m)override{sys.on_rte(c,m);}
        bool in_exception_frame()const noexcept override{return sys.in_exception_frame();}
        void on_untranslated(dream::sh4::Ctx& c,dream::Memory& m,std::uint32_t target)override{observe(c.pc,target);sys.untranslated.record(target,4,false);const auto returnTo=c.pr;c.pc=target;dream::devinterp::Options o;o.on_indirect=[&](auto from,auto to){observe(from,to);};dream::devinterp::Stats stats;dream::devinterp::run(c,m,returnTo,o,&stats);sys.interpreter_runs+=stats.runs;sys.interpreted_instructions+=stats.instructions;sys.interpreter_native_calls+=stats.native_calls;}
    } traceHooks(sys);dream::sh4::set_hooks(&traceHooks);
"""
  assert text.count(marker)==1;text=text.replace(marker,hooks+marker)
 source=work/('boot_assisted.cpp'if args.assisted else'boot_trace.cpp');source.write_text(text)

 stub=work/'trace_entry.cpp';stub.write_text('''#include "dream/runtime/sh4/abi.h"
#include <stdexcept>
namespace {void only_trace(dream::sh4::Ctx&,dream::Memory&){throw std::runtime_error("Private reference requires --interpret; trace sentinel is never game code");}const dream::sh4::FunctionEntry e{0x8c010000,only_trace};struct Register{Register(){dream::sh4::register_functions(&e,1);}} init;}
''')
 game_sources=[ROOT/'cache/aot/dreamcast_zero3ms/game_native.cpp',ROOT/'cache/aot/dreamcast_zero3ms/vectors_native.cpp']if args.assisted else[stub]
 sources=[source,*game_sources,*runtime_sources(),*[RUNTIME/'src/aica'/s for s in ['aica.cpp','mixer.cpp','arm7.cpp']],*[RUNTIME/'src/hle'/s for s in ['bios.cpp','flash.cpp']],RUNTIME/'src/gdrom/disc.cpp',*[RUNTIME/'src/devinterp'/s for s in ['interpreter.cpp','replay.cpp']],TRANSLATOR/'src/sh4/decoder.cpp',TRANSLATOR/'src/config/game_config.cpp']
 include=[RUNTIME/'include',TRANSLATOR/'include',DREAM/'third_party/tomlplusplus',ROOT/'third_party/libchdr/include',ROOT/'src/naomi']
 compiled=objects('g++',sources,include,work/'objects',['-DDREAM_DEV_INTERPRETER=1','-DTOML_EXCEPTIONS=0'])
 exe=work/('reference-assisted'if args.assisted else'reference-trace');subprocess.run(['g++',*map(str,compiled),'-L'+str(ROOT/'build/tools'),'-lalpha_chd','-Wl,-rpath,'+str(ROOT/'build/tools'),'-pthread','-o',str(exe)],check=True)
 (work/('build-assisted.json'if args.assisted else'build.json')).write_text(json.dumps(dict(private_reference_only=True,decoder_in_player=False,upstream_boot_sha256=hashlib.sha256(original.encode()).hexdigest(),trace_source_sha256=hashlib.sha256(text.encode()).hexdigest(),binary_sha256=hashlib.sha256(exe.read_bytes()).hexdigest()),indent=2));print(exe)
if __name__=='__main__':main()
