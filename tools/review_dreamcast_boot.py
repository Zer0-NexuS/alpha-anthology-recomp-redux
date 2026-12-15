#!/usr/bin/env python3
"""Private short boot-resource observer, built from the current strict-native inputs."""
import hashlib,json,re,subprocess
from pathlib import Path
from build_naomi_check import ROOT,objects
from build_dreamcast_session_replay import inputs

def main():
 work=ROOT/'build/dreamcast_boot_review';work.mkdir(exist_ok=True);original=ROOT/'src/dreamcast/session.cpp';source=original.read_text()
 def include(m):
  candidate=(original.parent/m[1]).resolve()
  return '#include "'+str(candidate)+'"'if candidate.exists()else m[0]
 source=re.sub(r'#include "([^"]+)"',include,source)
 key='services.on_read_complete=[&](auto lba,auto sectors,auto destination){'
 assert source.count(key)==1;source=source.replace(key,key+'std::fprintf(stderr,"BOOT_RESOURCE field=%llu lba=%u sectors=%u destination=%08x\\n",(unsigned long long)sys.spg.frames(),lba,sectors,destination);')
 observed=work/'session_boot_review.cpp';observed.write_text(source);sources,include=inputs();sources=[observed if s==original else s for s in sources]
 compiled=objects('g++',sources,include,ROOT/'build/dreamcast_session_replay/objects',['-DDREAM_ARM7_NATIVE_ONLY=1'])
 exe=work/'boot-review';subprocess.run(['g++',*map(str,compiled),'-L'+str(ROOT/'build/tools'),'-lalpha_chd','-Wl,-rpath,'+str(ROOT/'build/tools'),'-l:libvulkan.so.1','-l:libsodium.so.23','-pthread','-o',str(exe)],check=True)
 (work/'build.json').write_text(json.dumps(dict(private_resource_observer=True,source_sha256=hashlib.sha256(source.encode()).hexdigest(),executable_sha256=hashlib.sha256(exe.read_bytes()).hexdigest(),player_contains_observer=False),indent=2)+'\n');print(exe)
if __name__=='__main__':main()
