#!/usr/bin/env python3
"""Read-only private watch of text object pointers; no decoder or player hooks."""
from pathlib import Path
import hashlib,json,re,subprocess
from build_naomi_check import ROOT,DREAM,RUNTIME,objects

def main():
 work=ROOT/'build/dreamcast_language_trace';work.mkdir(exist_ok=True)
 source=(ROOT/'src/dreamcast/session.cpp').read_text().replace('#include "session.h"','#include "'+str(ROOT/'src/dreamcast/session.h')+'"')
 key='reset_character_modules();'
 observe='''m.watch_lo=0x0c1fa200;m.watch_hi=0x0c1fa290;m.on_watch_write=[&](std::uint32_t addr,std::uint32_t value,unsigned size){const auto a=addr&0x1fffffffu;if(size!=4||(a!=0x0c1fa22c&&a!=0x0c1fa25c&&a!=0x0c1fa28c))return;std::fprintf(stderr,"TEXT_POINTER field=%llu call_pc=%08x object=%08x script=%08x prefix=",(unsigned long long)sys.spg.frames(),c.pc,a-44,value);auto p=value&0x1fffffffu;if(p>=0x0c000000&&p+32<0x0d000000)for(unsigned i=0;i<32;++i)std::fprintf(stderr,"%02x",m.read8(value+i));std::fputc('\\n',stderr);};'''
 source=source.replace(key,key+observe);(work/'session_trace.cpp').write_text(source)
 # Rebuild from retained current native sources on a cold workspace. Historical
 # Japanese capture hashes stay in their original reports; they are not claimed
 # for this new executable. Pass --japanese to this diagnostic's runtime.
 from build_dreamcast_session_replay import inputs
 sources,include=inputs();sources=[work/'session_trace.cpp'if p==ROOT/'src/dreamcast/session.cpp'else p for p in sources]
 linked=objects('g++',sources,include,work/'objects',['-DDREAM_ARM7_NATIVE_ONLY=1'])
 exe=work/'language-trace';subprocess.run(['g++',*map(str,linked),'-L'+str(ROOT/'build/tools'),'-lalpha_chd','-Wl,-rpath,'+str(ROOT/'build/tools'),'-l:libvulkan.so.1','-l:libsodium.so.23','-pthread','-o',str(exe)],check=True)
 symbols=subprocess.check_output(['nm','-C','--defined-only',str(exe)],text=True);assert not re.search(r'dream::devinterp::|dream::sh4::decode\(|Arm7::(?:step|fetch|execute)\(',symbols)
 (work/'build.json').write_text(json.dumps(dict(private_selected_language_native_trace=True,cold_rebuild_from_retained_sources=True,decoder_absent=True,windows_execution=False,executable_sha256=hashlib.sha256(exe.read_bytes()).hexdigest()),indent=2)+'\n');print(exe)

if __name__=='__main__':main()
