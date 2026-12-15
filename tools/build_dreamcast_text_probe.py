#!/usr/bin/env python3
"""Private source-call trace for original Matching text. Never a player source."""
import hashlib,re,subprocess
from pathlib import Path
from build_naomi_check import ROOT
from sh4_native_adapters import adapt as native_adapt

def main():
 work=ROOT/'build/dreamcast_text_trace';work.mkdir(parents=True,exist_ok=True)
 header='''#pragma once
#include "dream/runtime/sh4/abi.h"
namespace alpha::dreamcast {extern thread_local std::uint32_t text_script_lo,text_script_hi;extern thread_local std::uint64_t text_field;void trace_text_call(dream::sh4::Ctx&,dream::Memory&,std::uint32_t,std::uint32_t);}
'''
 (work/'text_trace.h').write_text(header)
 source=native_adapt((ROOT/'cache/aot/dreamcast_zero3ms/game.cpp').read_text())
 pattern=re.compile(r'c\.pc = (0x[0-9a-f]+)u; (fn_([0-9a-f]+)\(c, m\)|call_indirect\(c, m, target\));')
 def trace(m):
  target='0x'+m[3]+'u'if m[3]else'target'
  return f'alpha::dreamcast::trace_text_call(c,m,{m[1]}u,{target}); '+m[0]
 source,count=pattern.subn(trace,source);assert count==6508
 (work/'game_texttrace.cpp').write_text('#include "text_trace.h"\n'+source)
 probe=(ROOT/'tests/dreamcast_session_replay.cpp').read_text().replace('#include "../src/dreamcast/session.h"','#include "'+str(ROOT/'src/dreamcast/session.h')+'"').replace('#include "naomi_compute_device.h"','#include "'+str(ROOT/'tests/naomi_compute_device.h')+'"').replace('#include "../src/naomi/vmu_files.h"','#include "vmu_files.h"')
 definitions='''
#include "text_trace.h"
#include <set>
namespace alpha::dreamcast {
thread_local std::uint32_t text_script_lo=0,text_script_hi=0;thread_local std::uint64_t text_field=0;
void trace_text_call(dream::sh4::Ctx& c,dream::Memory& m,std::uint32_t from,std::uint32_t target){
 if(!text_script_lo)return;bool found=false;for(unsigned i=4;i<15;++i){auto a=c.r[i]&0x1fffffffu;found|=a>=text_script_lo&&a<text_script_hi;}if(!found)return;
 static thread_local std::set<std::pair<std::uint32_t,std::uint32_t>> seen;if(!seen.emplace(from,target).second)return;
 std::fprintf(stderr,"TEXT_CALL field=%llu from=%08x target=%08x pr=%08x",(unsigned long long)text_field,from,target,c.pr);for(unsigned i=0;i<16;++i)std::fprintf(stderr," r%u=%08x",i,c.r[i]);std::fputc('\\n',stderr);
}
}
'''
 probe=probe.replace('int main(int argc,char**argv)',definitions+'\nint main(int argc,char**argv)')
 original=(ROOT/'cache/dreamcast/zero3ms/OP00.PAC').read_bytes();needle=original[0x7134:0x7134+48]
 observe='''alpha::dreamcast::text_field=f;if(!alpha::dreamcast::text_script_lo&&f%60==0){static constexpr std::uint8_t pattern[]={'''+','.join(map(str,needle))+'''};auto it=std::search(ram.begin(),ram.end(),std::begin(pattern),std::end(pattern));if(it!=ram.end()){alpha::dreamcast::text_script_lo=0x0c000000u+std::uint32_t(it-ram.begin());alpha::dreamcast::text_script_hi=alpha::dreamcast::text_script_lo+0x128;std::fprintf(stderr,"TEXT_SCRIPT field=%llu range=%08x..%08x\\n",(unsigned long long)f,alpha::dreamcast::text_script_lo,alpha::dreamcast::text_script_hi);}};'''
 key='host.inspect=[&](auto f,auto ram){';assert probe.count(key)==1;probe=probe.replace(key,key+observe)
 (work/'text_probe.cpp').write_text(probe)
 builder=(ROOT/'tools/build_dreamcast_session_replay.py').read_text()
 builder=builder.replace("sources=[ROOT/'tests/dreamcast_session_replay.cpp'","trace=ROOT/'build/dreamcast_text_trace';sources=[trace/'text_probe.cpp'")
 builder=builder.replace("ROOT/'cache/aot/dreamcast_zero3ms/game_native.cpp'","trace/'game_texttrace.cpp'")
 builder=builder.replace("exe=work/'session-replay';pending=work/'session-replay.partial'","exe=trace/'text-probe';pending=trace/'text-probe.partial'")
 builder=builder.replace("(work/'build.json')","(trace/'build.json')")
 namespace={'__name__':'__main__'};exec(compile(builder,str(ROOT/'tools/build_dreamcast_session_replay.py'),'exec'),namespace)
 print('Private text calls instrumented',count,'original_sha256',hashlib.sha256((ROOT/'cache/aot/dreamcast_zero3ms/game_native.cpp').read_bytes()).hexdigest())
if __name__=='__main__':main()
