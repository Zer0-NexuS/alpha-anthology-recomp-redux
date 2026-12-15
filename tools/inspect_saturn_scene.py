#!/usr/bin/env python3
"""Compile a graphics-only diagnostic, keeping pinned compositor code intact."""
import argparse
from pathlib import Path
import subprocess

ROOT=Path(__file__).resolve().parents[1]

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('fixture',type=Path)
    p.add_argument('--prefix',type=Path,default=Path('/tmp/alpha-saturn-canvas/scene-inspection'))
    args=p.parse_args()
    out=Path('/tmp/alpha-saturn-canvas');ref=Path('/tmp/alpha-saturn-reference')
    generated=out/'scene-inspection-composite.c'
    text=(out/'canvas_composite.c').read_text()
    text+='''
void alpha_saturn_inspect_cells(saturn *s){
 for(int n=0;n<4;++n){
  cell_cfg c;decode_cell_nbg(s,n,&c);
  printf("CELLS {\\"layer\\":%d,\\"enabled\\":%d,\\"scroll\\":[%d,%d],\\"zoom\\":[%d,%d],\\"span\\":[%u,%u],\\"pages\\":[%u,%u,%u,%u]}\\n",n,c.enabled,c.scroll_fx,c.scroll_fy,c.zoom_h,c.zoom_v,c.spanw_mask+1,c.spanh_mask+1,c.page[0],c.page[1],c.page[2],c.page[3]);
  if(n!=2)continue;
  int positions[]={-96,-88,-81,-80,-79,-73,-72,-71,-64,-56,0,351,415,431,432};
  for(unsigned i=0;i<sizeof(positions)/sizeof(positions[0]);++i){int opaque;uint32_t colour=cell_pixel(s,&c,positions[i],40,&opaque);
   printf("SAMPLE {\\"x\\":%d,\\"colour\\":%u,\\"opaque\\":%d,\\"pattern_address\\":%u,\\"pattern\\":[%u,%u],\\"character_address\\":%u,\\"palette\\":%u}\\n",positions[i],colour,opaque,c.pn_cached,c.pn_raw1,c.pn_raw2,c.pn_charaddr,c.pn_paladdr);
  }
 }
}
'''
    generated.write_text(text)
    includes=['-I'+str(d) for d in [ref/'include',ROOT/'src/saturn',ROOT/'third_party/SaturnRecomp/runner/include',ROOT/'third_party/SaturnRecomp/recompiler/include']]
    obj=generated.with_suffix('.o');exe=out/'scene-inspection'
    subprocess.run(['cc','-std=gnu11','-O2',*includes,'-c',str(generated),'-o',str(obj)],check=True)
    subprocess.run(['cc','-std=gnu11','-O2','-Wall','-Wextra','-Werror',*includes,str(ROOT/'tools/inspect_saturn_scene.c'),*map(str,ref.glob('*.o')),str(obj),'-L'+str(ROOT/'build/tools'),'-lalpha_chd','-Wl,-rpath,'+str(ROOT/'build/tools'),'-lm','-o',str(exe)],check=True)
    result=subprocess.run([str(exe),str(args.fixture),str(args.prefix)],capture_output=True,text=True)
    (ROOT/'evidence/saturn_scene_edge_inspection.log').write_text(result.stdout+result.stderr)
    if result.returncode:raise RuntimeError(result.stderr)
    print(result.stdout)

if __name__=='__main__':main()
