#!/usr/bin/env python3
"""Private experiment: original USA story bytes through Matching's native GPU path."""
from pathlib import Path
import hashlib,json,re,subprocess,sys
from build_naomi_check import ROOT
from sh4_native_adapters import adapt as native_adapt
sys.path.insert(0,str(ROOT/'third_party/dream-recomp/tools/dcdisc'))
from dcdisc.image import open_image as open_disc
from dcdisc.iso9660 import Iso9660

def adapt(source):
 source='#include "english_probe.h"\n'+source
 edits={
  0x8c065c5a:('c.r[0] += static_cast<std::uint32_t>(16);','c.r[0] += static_cast<std::uint32_t>(8);'),
  0x8c065c66:('c.r[2] = static_cast<std::uint32_t>(static_cast<std::int32_t>(static_cast<std::int16_t>(alpha::naomi::memory::read16(m,c.r[5])))); c.r[5] += 2;','c.r[2] = alpha::naomi::memory::read8(m,c.r[5]++);'),
  0x8c065c70:('c.r[2] = static_cast<std::uint32_t>(static_cast<std::int32_t>(static_cast<std::int16_t>(alpha::naomi::memory::read16(m,c.r[5])))); c.r[5] += 2;','c.r[2] = alpha::naomi::memory::read8(m,c.r[5]++);'),
  0x8c019aa2:('c.r[3] = static_cast<std::uint32_t>(static_cast<std::int32_t>(static_cast<std::int16_t>(alpha::naomi::memory::read16(m,c.r[12])))); c.r[12] += 2;','c.r[3] = alpha::naomi::memory::read8(m,c.r[12]++);'),
  0x8c019ae4:('c.r[4] = static_cast<std::uint32_t>(static_cast<std::int32_t>(static_cast<std::int16_t>(alpha::naomi::memory::read16(m,c.r[12])))); c.r[12] += 2;','c.r[4] = alpha::naomi::memory::read8(m,c.r[12]++);'),
  0x8c019b10:('c.fr[3] += c.fr[15];','c.fr[3] += 8.0f;'),
  0x8c019b54:('c.r[0] &= 15u;','c.r[0] = (c.r[0]-1u)&31u;'),
  0x8c019b58:('c.r[0] <<= 2;','c.r[0] <<= 1;'),
  0x8c019b68:('c.r[0] &= 240u;','c.r[0] = (((c.r[0]-1u)>>5)+5u)*16u;'),
  0x8c019b88:('c.fr[3] += c.fr[13];','c.fr[3] += 0.03125f;'),
  0x8c019bbe:('alpha::naomi::memory::write32(m,c.r[2], c.r[0]);','alpha::naomi::memory::write32(m,c.r[2], alpha::dreamcast::english_font_id);'),
  0x8c019bf4:('c.fr[1] += c.fr[2];','c.fr[1] += 8.0f;'),
  0x8c019c08:('c.r[3] = static_cast<std::uint32_t>(static_cast<std::int32_t>(static_cast<std::int16_t>(alpha::naomi::memory::read16(m,c.r[12])))); c.r[12] += 2;','c.r[3] = alpha::naomi::memory::read8(m,c.r[12]++);'),
 }
 for pc,(old,new) in edits.items():
  marker=f'// 0x{pc:08x}:'
  if marker not in source:continue
  at=source.index(marker);end=source.index('\n',at);begin=source.index('\n',end+1)if False else end+1
  stop=source.index('\n',begin);line=source[begin:stop];assert old in line,(hex(pc),line)
  source=source[:begin]+line.replace(old,f'if(alpha::dreamcast::english_probe){{{new}}}else{{{old}}}')+source[stop:]
 return source

def main():
 work=ROOT/'build/dreamcast_english_probe';work.mkdir(exist_ok=True)
 (work/'english_probe.h').write_text('#pragma once\nnamespace alpha::dreamcast {inline thread_local bool english_probe=false;extern thread_local unsigned english_font_id;}\n')
 for stem in ['game','extensions']:(work/(stem+'_english.cpp')).write_text(adapt(native_adapt((ROOT/f'cache/aot/dreamcast_zero3ms/{stem}.cpp').read_text())))
 import os
 os.environ['DCDISC_LIBCHDR']=str(ROOT/'build/tools/libalpha_chd.so')
 disc=open_disc(str(ROOT.parent/'upload/dreamcast/extracted/Street Fighter Zero 3 Saikyo-ryu Dojo for Matching Service (Japan).chd'));iso=Iso9660(disc);entry=next(x for x in iso.files()if x.path=='/OP00.PAC');disc.close()
 records=json.loads((ROOT/'reference/dreamcast_english_resources.json').read_text())['resource_records'];rows=[];slots=0
 for entry in records:
  if not re.fullmatch('/OP[0-9A-F]{2}.PAC',entry['name']):continue
  r=next(c for c in entry['chunks']if c['key']=='04000015');stem=r['resource_stem'];cache=ROOT/'cache/dreamcast/english_donor';jp=(cache/(stem+'_japanese.bin')).read_bytes();us=(cache/(stem+'_usa.bin')).read_bytes();assert len(us)<=len(jp);us=us.ljust(len(jp),b'\0');slots+=1
  for at,(before,after) in enumerate(zip(jp,us)):
   if before!=after:rows.append((entry['japanese_lba']*2048+r['japanese_offset']+at,before,after))
 assert slots==36;rows.sort()
 (work/'resource_probe.h').write_text('struct Change {std::uint64_t disk;unsigned char before,after;};\nstatic constexpr Change english_changes[]={'+','.join('{'+str(at)+'ull,'+str(a)+','+str(b)+'}'for at,a,b in rows)+'};\n')
 source=(ROOT/'src/dreamcast/session.cpp').read_text().replace('#include "session.h"','#include "'+str(ROOT/'src/dreamcast/session.h')+'"\n#include "english_probe.h"\n#include "resource_probe.h"')
 source=source.replace('localize_resource_read(lba,sectors,destination,m);','')
 source='namespace alpha::dreamcast {thread_local unsigned english_font_id=1004;}\n'+source
 source=source.replace('reset_character_modules();','reset_character_modules();english_probe=host.language==GameLanguage::English;')
 key='install_character_module(lba,sectors,destination,m);'
 source=source.replace(key,key+'if(english_probe){const auto start=std::uint64_t(lba)*2048,end=start+std::uint64_t(sectors)*2048;auto it=std::lower_bound(std::begin(english_changes),std::end(english_changes),start,[](const auto&ch,auto a){return ch.disk<a;});for(;it!=std::end(english_changes)&&it->disk<end;++it){auto addr=destination+std::uint32_t(it->disk-start);if(m.read8(addr)!=it->before)throw std::runtime_error("English donor source mismatch");m.write8(addr,it->after);}}')
 (work/'session_english.cpp').write_text(source)
 probe=(ROOT/'tests/dreamcast_session_replay.cpp').read_text().replace('#include "../src/dreamcast/session.h"','#include "'+str(ROOT/'src/dreamcast/session.h')+'"').replace('#include "naomi_compute_device.h"','#include "'+str(ROOT/'tests/naomi_compute_device.h')+'"').replace('#include "../src/naomi/vmu_files.h"','#include "vmu_files.h"')
 probe='#include \"english_probe.h\"\n'+probe
 probe=probe.replace('alpha::dreamcast::HostCallbacks host;','alpha::dreamcast::HostCallbacks host;alpha::dreamcast::english_font_id=std::getenv("ALPHA_DC_FONT_ID")?std::strtoul(std::getenv("ALPHA_DC_FONT_ID"),nullptr,0):1004;host.language=std::getenv("ALPHA_JAPANESE")?alpha::GameLanguage::Japanese:alpha::GameLanguage::English;')
 (work/'english_test.cpp').write_text(probe)
 builder=(ROOT/'tools/build_dreamcast_session_replay.py').read_text().replace("sources=[ROOT/'tests/dreamcast_session_replay.cpp'","trace=ROOT/'build/dreamcast_english_probe';sources=[trace/'english_test.cpp'")
 for a,b in [('src/dreamcast/session.cpp','session_english.cpp'),('cache/aot/dreamcast_zero3ms/game_native.cpp','game_english.cpp'),('cache/aot/dreamcast_zero3ms/extensions_native.cpp','extensions_english.cpp')]:builder=builder.replace("ROOT/'"+a+"'","trace/'"+b+"'")
 builder=builder.replace("exe=work/'session-replay';pending=work/'session-replay.partial'","exe=trace/'english-probe';pending=trace/'english-probe.partial'").replace("(work/'build.json')","(trace/'build.json')")
 exec(compile(builder,str(ROOT/'tools/build_dreamcast_session_replay.py'),'exec'),{'__name__':'__main__'})
if __name__=='__main__':main()
