#!/usr/bin/env python3
"""Compare literal HLSL background-address math with the independent C sampler."""
import argparse,json,subprocess
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--shader',type=Path,default=ROOT/'src/saturn/shaders/vdp2.hlsl')
    parser.add_argument('--label')
    parser.add_argument('--cell',action='store_true',help='Check normal tiled backgrounds instead of bitmaps')
    args=parser.parse_args()
    if args.label is None:args.label='saturn_cell_shader' if args.cell else 'saturn_bitmap_shader'
    if not args.label.replace('_','').isalnum():parser.error('Use a simple report label')
    work=ROOT/'build/saturn_bitmap_shader';work.mkdir(exist_ok=True)
    shader=args.shader.read_text()
    start=shader.index('static const uint V2MASK');end=shader.index('// SFCCMD') if args.cell else shader.index('Dot cell_dot(')
    (work/'bitmap_kernel.inc').write_text(shader[start:end])
    original=ROOT/'third_party/SaturnRecomp/runner/src/vdp2.c'
    wrapper='#include '+json.dumps(str(original))+'\n'+'''static cell_cfg alpha_bitmap_cfg;static saturn *alpha_bitmap_machine;
void alpha_bitmap_reference_begin(saturn *s,int n){
    nbg_cfg normal;alpha_bitmap_machine=s;decode_nbg(s,n,&normal);decode_cell_nbg(s,n,&alpha_bitmap_cfg);
    alpha_bitmap_cfg.lsc_on=normal.lsc_on;alpha_bitmap_cfg.ls_x=normal.ls_x;alpha_bitmap_cfg.ls_y=normal.ls_y;alpha_bitmap_cfg.ls_z=normal.ls_z;
}
uint32_t alpha_bitmap_reference_dot(int x,int y,int *opaque){*opaque=0;return cell_pixel(alpha_bitmap_machine,&alpha_bitmap_cfg,x,y,opaque);}
'''
    (work/'reference.c').write_text(wrapper)
    include=['-I'+str(p) for p in [Path('/tmp/alpha-saturn-reference/include'),ROOT/'src/saturn',ROOT/'third_party/SaturnRecomp/runner/include',work]]
    subprocess.run(['cc','-std=gnu11','-O2','-ffunction-sections','-fdata-sections',*include,'-c',str(work/'reference.c'),'-o',str(work/'reference.o')],check=True)
    exe=work/'bitmap-check'
    source=ROOT/('tests/saturn_cell_shader.cpp' if args.cell else 'tests/saturn_bitmap_shader.cpp')
    subprocess.run(['c++','-std=c++20','-O2',*include,str(source),str(work/'reference.o'),'-Wl,--gc-sections','-o',str(exe)],check=True)
    run=subprocess.run([str(exe)],capture_output=True,text=True)
    (ROOT/f'evidence/{args.label}.log').write_text(run.stdout+run.stderr)
    print(run.stdout+run.stderr)
    rows=[json.loads(s) for s in run.stdout.splitlines() if s.startswith('{')]
    if len(rows)==1:
        import hashlib
        rows[0]['source_hlsl_sha256']=hashlib.sha256(shader.encode()).hexdigest()
        (ROOT/f'evidence/{args.label}.json').write_text(json.dumps(rows[0],indent=2)+'\n')
    raise SystemExit(run.returncode)
if __name__=='__main__':main()
