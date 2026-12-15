#!/usr/bin/env python3
"""Build the pinned offline HLSL-to-native-D3D compiler in private build space."""
from pathlib import Path
import hashlib,json,os,subprocess,tarfile,urllib.request,concurrent.futures
ROOT=Path(__file__).resolve().parents[1]
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def main():
 base=ROOT/'build/vkd3d-compiler';base.mkdir(exist_ok=True);archive=ROOT/'cache/build/vkd3d-2.2.tar.xz'
 if sha(archive)!='6f8cdbfc52e36eb74ab6aff42b1e958c3d9af912ab8f23d16d63711f2bab051b':raise ValueError('Compiler source fingerprint differs')
 source=base/'vkd3d-2.2'
 if not source.exists():
  with tarfile.open(archive) as t:t.extractall(base,filter='data')
 deps=base/'prereqs';deps.mkdir(exist_ok=True);prefix=deps/'prefix';rows=json.loads((ROOT/'reference/saturn_shader_compiler_prereqs.json').read_text())
 def install(row):
  file=deps/Path(row['Filename']).name
  if not file.exists() or sha(file)!=row['SHA256']:
   with urllib.request.urlopen('https://deb.debian.org/debian/'+row['Filename'],timeout=45) as r:file.write_bytes(r.read())
  if sha(file)!=row['SHA256']:raise ValueError('Prerequisite checksum differs: '+row['Package'])
  subprocess.run(['dpkg-deb','-x',str(file),str(prefix)],check=True)
 with concurrent.futures.ThreadPoolExecutor(max_workers=4) as pool:list(pool.map(install,rows))
 env={**os.environ,'PATH':str(prefix/'usr/bin')+os.pathsep+os.environ['PATH'],'PERL5LIB':str(prefix/'usr/share/perl5'),'BISON_PKGDATADIR':str(prefix/'usr/share/bison'),'M4':str(prefix/'usr/bin/m4'),'am__fastdepOBJC_TRUE':'#','am__fastdepOBJC_FALSE':''}
 out=base/'out';out.mkdir(exist_ok=True)
 args=['bash',str(source/'configure'),'--disable-maintainer-mode','--disable-tests','--disable-demos','--disable-shared','--without-xcb','--without-opengl','--without-metal','--without-ncurses','CPPFLAGS=-I'+str(prefix/'usr/include'),'LDFLAGS=-L'+str(prefix/'usr/lib/x86_64-linux-gnu'),'CFLAGS=-O2']
 subprocess.run(args,cwd=out,env=env,check=True)
 subprocess.run(['make','-j4','include/private/vkd3d_version.h','include/private/spirv_grammar.h'],cwd=out,env=env,check=True)
 subprocess.run(['make','-j4','vkd3d-compiler','CFLAGS=-O2'],cwd=out,env=env,check=True)
 print(json.dumps(dict(binary=str(out/'vkd3d-compiler'),sha256=sha(out/'vkd3d-compiler'),source_modified=False,runtime_player_dependency=False)))
if __name__=='__main__':main()
