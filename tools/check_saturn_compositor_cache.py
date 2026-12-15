#!/usr/bin/env python3
"""Reproduce independent pixel and before/after graphics-only cache checks."""
import hashlib
import json
import lzma
from pathlib import Path
import subprocess
import tarfile
from build_saturn_desktop import ROOT,REF
def sha(data):return hashlib.sha256(data).hexdigest()
def run(command):return subprocess.run(list(map(str,command)),capture_output=True,text=True,check=True)
def main():
 work=ROOT/'build/saturn_performance';work.mkdir(exist_ok=True)
 run(['python',ROOT/'tools/build_saturn_compositor.py','--check-cache'])
 run(['cc','-O2',ROOT/'tests/saturn_compositor_cache.c','/tmp/alpha-saturn-canvas/cache_check.o','-Wl,--gc-sections','-o',work/'cache-check'])
 points=json.loads(run([work/'cache-check']).stdout)
 baseline=json.loads((ROOT/'reference/saturn_compositor_cache_baseline.json').read_text());packed=(ROOT/baseline['source_file']).read_bytes();source=lzma.decompress(packed)
 if sha(packed)!=baseline['compressed_sha256'] or sha(source)!=baseline['source_sha256']:raise ValueError('Original compositor baseline differs')
 before=work/'composite-before.c';before.write_bytes(source)
 include=['-I'+str(p) for p in [REF/'include',ROOT/'src/saturn',ROOT/'third_party/SaturnRecomp/runner/include']]
 names=['alpha_saturn_canvas_composite','alpha_canvas_cell_debug','alpha_canvas_source_size']
 run(['cc','-std=gnu11','-O2','-ffunction-sections','-fdata-sections',*include,*['-D'+n+'=alpha_before_'+n for n in names],'-c',before,'-o',work/'composite-reference.o'])
 run(['cc','-std=gnu11','-O2',*include,ROOT/'tests/saturn_compositor_frames.c',work/'composite-reference.o','/tmp/alpha-saturn-canvas/canvas_composite.o',REF/'vdp2.o','-Wl,--gc-sections','-o',work/'frame-cache-check'])
 directory=work/'frame-fixtures';directory.mkdir(exist_ok=True);fixtures=[]
 with tarfile.open(ROOT/'cache/oracle/saturn/compositor_cache_fixtures.tar.xz') as t:
  manifest=json.load(t.extractfile('MANIFEST.json'))
  if not manifest['graphics_only'] or manifest['cpu_resume_permitted']:raise ValueError('Unexpected fixture purpose')
  for row in manifest['files']:
   name=Path(row['name'])
   if name.name!=row['name']:raise ValueError('Unsafe fixture path')
   data=t.extractfile(row['name']).read()
   if len(data)!=row['bytes'] or sha(data)!=row['sha256']:raise ValueError('Fixture differs')
   path=directory/name;path.write_bytes(data);fixtures.append(path)
 frames=json.loads(run([work/'frame-cache-check',*fixtures]).stdout)
 if not points['passed'] or not frames['passed']:raise ValueError('Compositor cache comparison failed')
 (ROOT/'evidence/saturn_compositor_cache_check.json').write_text(json.dumps(points,indent=2)+'\n')
 (ROOT/'evidence/saturn_compositor_cache_frames.json').write_text(json.dumps(frames,indent=2)+'\n')
 print(json.dumps({'points':points,'frames':frames},indent=2))
if __name__=='__main__':main()
