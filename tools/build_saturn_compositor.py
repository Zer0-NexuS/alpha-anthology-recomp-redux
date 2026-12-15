#!/usr/bin/env python3
"""Specialize the pinned compositor for a host-owned native scene canvas."""
import argparse
import hashlib
import json
from pathlib import Path
import subprocess

ROOT=Path(__file__).resolve().parents[1]
OUT=Path('/tmp/alpha-saturn-canvas')
SOURCE=ROOT/'third_party/SaturnRecomp/runner/src/vdp2.c'

def main():
    parser=argparse.ArgumentParser(description=__doc__);parser.add_argument('--check-cache',action='store_true');args=parser.parse_args()
    OUT.mkdir(exist_ok=True);text=SOURCE.read_text();original=text
    def replace(before,after,count=1):
        nonlocal text
        if text.count(before)!=count:raise ValueError('Pinned compositor anchor changed: '+before)
        text=text.replace(before,after)
    replace('void vdp2_render(saturn *s, uint32_t *out, int w, int h, int force_on)',
        'void alpha_saturn_canvas_composite(saturn *s, uint32_t *out, int w, int h, int force_on, int origin_x, int origin_y, uint64_t owner_key)')
    replace('const uint8_t *sp_win, uint8_t *out)\n{','const uint8_t *sp_win, uint8_t *out, int origin_x)\n{')
    replace('    int logic_or = !ws->logic_and;',
        '    int logic_or = !ws->logic_and;\n    int source_w, source_h;vdp2_display_size(s,&source_w,&source_h);(void)source_h;')
    anchor='        if (inverted != logic_or) {'
    replace(anchor,'''        if(sx==0 && ex>=source_w-1){sx=0;ex=w-1;}
        else{sx+=origin_x;ex+=origin_x;}
'''+anchor)
    for before,after in [
        ('win_calc(s, &ws_sp, y, w, NULL, win_sp)','win_calc(s, &ws_sp, y-origin_y, w, NULL, win_sp, origin_x)'),
        ('win_calc(s, &ws_bg[n], y, w, sp_winbit, win_bg[n])','win_calc(s, &ws_bg[n], y-origin_y, w, sp_winbit, win_bg[n], origin_x)'),
        ('win_calc(s, &ws_cc, y, w, sp_winbit, win_cc)','win_calc(s, &ws_cc, y-origin_y, w, sp_winbit, win_cc, origin_x)'),
        ('BG_HASH(s->vdp2_vram_epoch); BG_HASH(s->cram_epoch);','BG_HASH(owner_key); BG_HASH((uint32_t)origin_x); BG_HASH((uint32_t)origin_y);\n        BG_HASH(s->vdp2_vram_epoch); BG_HASH(s->cram_epoch);'),
        ('uint32_t backc = back_colour(s, y);','uint32_t backc = back_colour(s, y-origin_y);'),
        ('const int rot_y = y >> sp_yshift;','const int rot_y = (y-origin_y) >> sp_yshift;'),
        ('uint32_t ka = rp.KA + (uint32_t)(rp.dKAst * rot_y);','uint32_t ka = rp.KA + (uint32_t)(rp.dKAst * rot_y) - (uint32_t)(rp.dKAx * (origin_x >> rot_xshift));'),
        ('int mx = x, my = y;','int mx = x-origin_x, my = y-origin_y;'),
        ('if (mz_on & (1u << n)) { mx = x - (x % mz_h); my = y - (y % mz_v); }','if (mz_on & (1u << n)) { mx-=((mx % mz_h)+mz_h)%mz_h; my-=((my % mz_v)+mz_v)%mz_v; }'),
        ('int rx = x, ry = y;','int rx = x-origin_x, ry = y-origin_y;'),
        ('const int rot_x = x >> rot_xshift;','const int rot_x = (x-origin_x) >> rot_xshift;')]:replace(before,after)
    replace('static uint32_t cram_colour(saturn *s, uint32_t index)','static uint32_t alpha_cram_colour_source(saturn *s, uint32_t index)')
    replace('static int cram_msb(saturn *s, uint32_t index)','static int alpha_cram_msb_source(saturn *s, uint32_t index)')
    replace('/* btm + (top - btm) * topw / 32, per channel', '#include "compositor_cache.inc"\n\n/* btm + (top - btm) * topw / 32, per channel')
    replace('    uint32_t pn_cached;','    unsigned alpha_tile_x,alpha_tile_y;\n    int alpha_tile_valid;\n    uint32_t pn_cached;')
    replace('        if (use_over_pattern) goto pattern_name_ready;', '''        /* A source-pattern coordinate identifies the same immutable name
         * throughout this frame. Reuse its decoded fields before repeating
         * the plane/page walk for every dot of that 8/16-pixel pattern. */
        if(!use_over_pattern && alpha_canvas_cache_enabled()){
            unsigned tile_x=px>>c->pat_sh,tile_y=py>>c->pat_sh;
            if(c->pn_valid && c->alpha_tile_valid && c->alpha_tile_x==tile_x && c->alpha_tile_y==tile_y){
                #ifdef ALPHA_SATURN_RENDER_CACHE_DIAGNOSTICS
                ++alpha_pattern_cache_hits;
                #endif
                charaddr=c->pn_charaddr;paladdr=c->pn_paladdr;
                flip=c->pn_flip;sp=c->pn_sp;goto alpha_pattern_texel;
            }
            c->alpha_tile_valid=1;c->alpha_tile_x=tile_x;c->alpha_tile_y=tile_y;
        }else c->alpha_tile_valid=0;
        if (use_over_pattern) goto pattern_name_ready;''')
    replace('    c->sp_bit = sp;\n    cx = (int)(px & c->pat_mask);','alpha_pattern_texel:\n    c->sp_bit = sp;\n    cx = (int)(px & c->pat_mask);')
    replace('    nbg_cfg cfg[4];\n    cell_cfg ccfg[4], rbg0;', '''    alpha_palette_scope palette_scope __attribute__((cleanup(alpha_palette_end)))={alpha_canvas_palette_machine};
    alpha_palette_begin(s);
    nbg_cfg cfg[4];
    cell_cfg ccfg[4], rbg0;''')
    prefix='''#include "saturn.h"
#include "canvas_composite.h"
void alpha_canvas_source_size(saturn *,int *,int *);
#define vdp2_display_size alpha_canvas_source_size
#define vdp2_cell_debug alpha_canvas_cell_debug
'''
    generated=OUT/'canvas_composite.c';generated.write_text(prefix+text)
    obj=OUT/'canvas_composite.o';private=Path('/tmp/alpha-saturn-reference/include')
    subprocess.run(['cc','-std=gnu11','-O2','-ffunction-sections','-fdata-sections','-I'+str(private),
        '-I'+str(ROOT/'src/saturn'),'-I'+str(ROOT/'third_party/SaturnRecomp/runner/include'),
        '-c',str(generated),'-o',str(obj)],check=True)
    if args.check_cache:
        start=original.index('static uint32_t cell_pixel(saturn *s, cell_cfg *c, int x, int y,')
        end=original.index('/* NBG n in cell mode. */',start)
        reference=original[start:end].replace('cell_pixel(', 'alpha_reference_cell_pixel(',1).replace('cram_colour(', 'alpha_cram_colour_source(').replace('cram_msb(', 'alpha_cram_msb_source(')
        checker=OUT/'cache_check.c';checker.write_text(prefix+text+'\n'+reference+'\n'+(ROOT/'tests/saturn_compositor_cache.inc').read_text())
        subprocess.run(['cc','-std=gnu11','-O2','-DALPHA_SATURN_RENDER_CACHE_DIAGNOSTICS','-ffunction-sections','-fdata-sections','-I'+str(private),'-I'+str(ROOT/'src/saturn'),'-I'+str(ROOT/'third_party/SaturnRecomp/runner/include'),'-c',str(checker),'-o',str(OUT/'cache_check.o')],check=True)
    report=dict(source_sha256=hashlib.sha256(SOURCE.read_bytes()).hexdigest(),
        generated_sha256=hashlib.sha256(generated.read_bytes()).hexdigest(),object_sha256=hashlib.sha256(obj.read_bytes()).hexdigest(),
        native_origin_aware_sampling=True,owner_aware_background_cache=True,frame_palette_cache=True,source_pattern_cache=True,identity_verification_pending=True,
        required_384_512_viewports_verified=False)
    (ROOT/'evidence/saturn_canvas_compositor_build.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))

if __name__=='__main__':main()
