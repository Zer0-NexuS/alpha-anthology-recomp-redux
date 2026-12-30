#!/usr/bin/env python3
"""Adapt pinned native MAX geometry functions to the anthology's AOT runtime."""
from pathlib import Path
import hashlib,json,re
ROOT=Path(__file__).resolve().parents[1]
SOURCES=['object/screen.c','object/sprite_grid.c','stage/tiles.c',
         'object/sprite.c','object/sprite_drawers.c','object/single_draw.c',
         'object/super_backdrop.c','object/mask_layer.c','object/text_boxes.c','object/frame.c',
         'object/hud.c','object/shapes.c','object/draw_kinds.c']
def generate(output):
 output.mkdir(parents=True,exist_ok=True);reference=ROOT/'third_party/a3mx_reference/src/core';sources=[];addresses=set();calls=set();bindings=[]
 # The supplied camera measurements define the original safe view at either
 # wall. Read only their coordinates; the coloured placeholder PNGs are never
 # loaded or included in a player. Do not quantise these edges to whole tiles.
 envelopes=[[[0,0] for _ in range(3)] for _ in range(42)];measurements=[]
 for path in sorted((ROOT/'third_party/a3mx_reference/assets/extensions/stages').glob('*/widescreen.json')):
  stage=int(path.parent.name[:2],16);data=json.loads(path.read_text())
  for plane in range(3):
   left=data.get(f'layer{plane}_left');right=data.get(f'layer{plane}_right')
   if left is not None and right is not None:
    lo,hi=int(left)+56,int(right)+8
    if 0<=lo<hi<=1024 and hi-lo>=384:envelopes[stage][plane]=[lo,hi]
  measurements.append(dict(source=str(path.relative_to(ROOT)),sha256=hashlib.sha256(path.read_bytes()).hexdigest()))
 for alias,target in [(0x12,4),(0x13,0x11),(0x14,6),(0x1f,0x1e)]:envelopes[alias]=envelopes[target]
 (output/'stage_art_envelopes.h').write_text('/* Generated from pinned original-camera measurements; no placeholder art. */\nstatic const short alpha_max_stage_envelopes[42][3][2] = '+json.dumps(envelopes).replace('[','{').replace(']','}')+';\n')
 (output/'stage_art_envelopes.json').write_text(json.dumps(dict(envelopes=envelopes,sources=measurements,scope='Safe original camera-view envelopes, intersected with actual map presence at runtime; no texel decoding.'),indent=2)+'\n')
 # Original stage objects can update X themselves, including Ryu's half-rate
 # panorama (kind2). A zero anchor does not mean a zero camera-follow rate.
 object_source=reference/'stage/objects.c';object_text=object_source.read_text()
 pattern=r'follow_kind\(c, &\(const FollowKind\)\{ (0x[0-9A-F]+u), (FOLLOW_[A-Z_0-9]+), (RATE_[A-Z_0-9]+), (\d+), [A-Z_]+, (\d+), (\d+) \}\);'
 follow_rules=[]
 for match in re.finditer(pattern,object_text):
  headers=re.findall(r'SFA_FUNC\([0-9A-F]+, stage_object_kind_(\d+)\)',object_text[:match.start()]);assert headers
  follow_rules.append((headers[-1],*match.groups()))
 assert len(follow_rules)==object_text.count('follow_kind(c, &(const FollowKind){')==27
 assert len({r[0]for r in follow_rules})==27
 lines=['/* Original stage/objects.c follow policies; presentation only. */','static inline int alpha_max_stage_follow_rate(unsigned kind,unsigned anchor,int condition,int stored){','switch(kind){','case 2:return anchor==0?8:0;']
 for kind,table,follow,rate,frame,xrate,yrate in follow_rules:
  condition={'FOLLOW_ALWAYS':'1','FOLLOW_UNLESS_CAMERA':'anchor==0','FOLLOW_IF_26':'condition!=0'}[follow]
  expression='stored&127'if rate in ['RATE_7BITS','RATE_7BITS_SIGNED']else xrate if int(xrate)else'stored'
  lines.append(f'case {kind}:return ({condition})?({expression}):0;')
 lines+=['default:return 0;','}','}'];(output/'stage_sprite_follow.h').write_text('\n'.join(lines)+'\n')
 bindings.append(dict(source='stage/objects.c: original camera-follow policies',sha256=hashlib.sha256(object_source.read_bytes()).hexdigest()))
 for name in SOURCES:
  original=reference/name;text=original.read_text()
  addresses.update(re.findall(r'SFA_FUNC(?:_WRAPPED)?\(([0-9A-F]{8}),',text));calls.update(re.findall(r'void f_([0-9A-F]{8})\(Cpu \*c\)',text));text=text.replace('#include "../decomp.h"','#include "native_layout_adapter.h"')
  if name=='stage/tiles.c':
   text=text.replace('} Grid;', '    int cover_width;\n} Grid;',1)
   text=text.replace('/* One tile: its palette,', '#include "native_stage_framing.h"\n\n/* One tile: its palette,')
   text=text.replace('static void draw_grid(Cpu *c, gaddr st, const Grid *g) {', '''static void draw_grid(Cpu *c, gaddr st, const Grid *g) {
    const int mirror=scene_mirror, oversize_scene=scene_oversize;
    if(rt_widescreen&&alpha_max_scene_stage(*W(0x08AD8FECu),S16(GAME),S16(GAME+2),S16(GAME+4)))
        scene_mirror=scene_oversize=0;
    int saved_motion_offset=stage_motion_begin(st,g);
    StageFraming framing=stage_frame_begin(st,g);
    Grid shown=*g;
    shown.cover_width=framing.cover_width;
    if(rt_widescreen){int left=64+S16(st+GRID_OFS_X)+S16(st+GRID_X0);
        shown.wide_tiles=left>=0?(left+g->size-1)/g->size:-((-left)/g->size);}
    g=&shown;''')
   edge='    if (flip & 0x10000000u) { int32_t s = l; l = r; r = s; }'
   if text.count(edge)!=1:raise ValueError('Native stage quad edges changed')
   text=text.replace(edge,'''    if (g->cover_width) {
        l = cover_coordinate(l, 192, g->cover_width);
        r = cover_coordinate(r, 192, g->cover_width);
        t = cover_coordinate(t, 120, g->cover_width);
        b = cover_coordinate(b, 120, g->cover_width);
    }
'''+edge)
   end='''        *W(st + GRID_LINE) += (uint32_t)(S16(st + GRID_LINE_STEP) << 2);
    }
}'''
   if text.count(end)!=1:raise ValueError('Native stage grid row boundary changed')
   text=text.replace(end,end[:-1]+'    stage_frame_end(st,framing);\n    SET16(st+GRID_OFS_X,saved_motion_offset);\n    scene_mirror=mirror;\n    scene_oversize=oversize_scene;\n}')
   # Developer-only provenance for a selected stage pixel. The Windows player
   # contains neither this trace nor a software raster dependency.
   text=text.replace('/* One tile: its palette,', '''#ifndef _WIN32
#include <stdio.h>
static int trace_stage_pixel(gaddr st, const Grid *g, unsigned *px, unsigned *py) {
    const char *spec = getenv("MAX_STAGE_TILE_TRACE");unsigned frame;
    if (!spec || sscanf(spec, "%u,%u,%u", &frame, px, py) != 3 ||
        psp_display_vblanks() + 1 != frame || *px >= 512 || *py >= 224) return 0;
    int l = S16(st + GRID_X) + S16(st + GRID_OFS_X) + 64;
    int r = l + S16(st + GRID_STEP_X), t = S16(st + GRID_TOP)-8, b = S16(st + GRID_BOTTOM)-8;
    if ((int)*px < l || (int)*px >= r || (int)*py < t || (int)*py >= b) return 0;
    fprintf(stderr, "MAX_STAGE_TILE kind=%02X size=%d xy=%d,%d..%d,%d mapcol=%d column=%u count=%d row=%u tile=%08X word=%08X edge=%d\\n",
        S16(st + GRID_KIND),g->size,l,t,r,b,S16(st + GRID_MAP_COL),*W(st + GRID_COL),S16(st + GRID_COL_BACK),*W(st + GRID_ROW),*W(st + GRID_TILE),*W(*W(st + GRID_TILE)),scene_edge_side);
    gaddr row = *W(st + GRID_LINE) - (uint32_t)(S16(st + GRID_MAP_COL) * 4);
    fprintf(stderr, "MAX_STAGE_ROW %08X", row);
    for(int i=0;i<S16(st + GRID_COL_BACK) && i<64;++i)fprintf(stderr, " %08X",*W(row+(uint32_t)i*4));
    fputc('\\n',stderr);return 1;
}
#endif

/* One tile: its palette,''')
   anchor='    CALL3(f_089E1618, QUAD, 4, blend ? 0x80000060u : 0x80000020u);'
   if text.count(anchor)!=1:raise ValueError('Native stage tile emission point changed')
   text=text.replace(anchor,'''#ifndef _WIN32
    unsigned trace_x=0,trace_y=0;int traced=trace_stage_pixel(st,g,&trace_x,&trace_y);
    uint16_t before=traced?psp_read16(0x04088000u+(trace_y*512+trace_x)*2):0;
#endif
'''+'    stage_truck_shadow(c,st,t,b,v,flip,z);\n'+anchor+'''
#ifndef _WIN32
    if(traced)fprintf(stderr,"MAX_STAGE_WRITE %04X/%04X uv=%d,%d flip=%08X\\n",before,psp_read16(0x04088000u+(trace_y*512+trace_x)*2),u,v,flip);
#endif''')
   text=text.replace('            if (strip_left && r < 0) {', '''#ifndef _WIN32
            unsigned trace_grid_x=0,trace_grid_y=0;
            (void)trace_stage_pixel(st,g,&trace_grid_x,&trace_grid_y);
#endif
            if (strip_left && r < 0) {''')
   text=text.replace('GRID_B268 = { 16, 25, 31, 3,','GRID_B268 = { 16, 25, 33, 4,')
   text=text.replace('int32_t d = (p - mid) * 5; return mid + (d >= 0 ? d / 4 : -((-d + 3) / 4));','int32_t d = (p - mid) * 4; return mid + (d >= 0 ? d / 3 : -((-d + 2) / 3));')
   text=text.replace('static uint32_t scene_flip;', 'static int scene_edge_side;\nstatic uint32_t scene_flip;')
  if name=='object/screen.c':
   text=text.replace('#define SCREEN_W_WIDE 480.0f','#define SCREEN_W_WIDE 512.0f')
   text=text.replace('x0 + 432','x0 + 448').replace('x0 - 48','x0 - 64').replace('0x1D0','0x1C0')
  if name=='object/sprite_grid.c':
   text,n=re.subn(r'(#define WIDE_LEFT\s+)\(-96\)',r'\g<1>(-128)',text)
   if n!=1:raise ValueError('The native sprite-grid left limit changed')
   text=text.replace('x0 - 48','x0 - 64').replace('x0 + 48','x0 + 64')
   text=text.replace('col < split ? -48 : 48','col < split ? -64 : 64')
   text=text.replace('#define MARGIN_W  48','#define MARGIN_W  64').replace('1.25f','(4.0f/3.0f)')
   anchor='    if (sprite_grid_margins_only) return;'
   health='''    if ((sprite_grid_hud_health_side == 2 && cols == 22) ||
        ((sprite_grid_hud_health_side == -1 || sprite_grid_hud_health_side == 1) && cols == 12)) {
        /* Keep caps and portrait sockets at their original pixel dimensions.
           An interior edge column continues the bar without repeating the
           sloped score decoration or rescaling the original sprite grid. */
        int col = cols - (int)*W(ds + DS_COLS_LEFT);
        int wing = alpha_max_native_stage_side();
        int16_t keep[4];for (int i = 0; i < 4; ++i) keep[i] = S16(v + 16 * i);
        int shared_frame = sprite_grid_hud_health_side == 2;
        int shift = shared_frame ? (col < 2 ? -wing : col >= 20 ? wing : 0)
                                 : sprite_grid_hud_health_side < 0 ? (col < 3 ? -wing : 0) : (col >= 9 ? wing : 0);
        if (shift) for (int i = 0; i < 4; ++i) SET16(v + 16 * i, keep[i] + shift);
        CALL5(f_089E1950, v, 4, flags, blend, effect);
        int extend_left = shared_frame ? col == 2 : sprite_grid_hud_health_side < 0 && col == 3;
        int extend_right = shared_frame ? col == 19 : sprite_grid_hud_health_side > 0 && col == 8;
        if (extend_left || extend_right) {
            int16_t uv[4];for (int i = 0; i < 4; ++i) uv[i] = S16(v + 16 * i + 6);
            int left = extend_left;
            int edge = left ? keep[0] : keep[2];
            int u = left ? uv[0] : uv[2];
            if (left ? uv[0] > uv[2] : uv[2] > uv[0]) --u;
            for (int i = 0; i < 4; ++i) {
                SET16(v + 16 * i, i < 2 ? (left ? edge - wing : edge) : (left ? edge : edge + wing));
                SET16(v + 16 * i + 6, u);
            }
            CALL5(f_089E1950, v, 4, flags, blend, effect);
            for (int i = 0; i < 4; ++i) SET16(v + 16 * i + 6, uv[i]);
        }
        for (int i = 0; i < 4; ++i) SET16(v + 16 * i, keep[i]);
        return;
    }
'''
   text=text.replace('int sprite_grid_clip_x;','int sprite_grid_hud_health_side;\nint sprite_grid_clip_x;')
   if text.count(anchor)!=1:raise ValueError('Native sprite emission boundary changed')
   text=text.replace(anchor,anchor+'\n'+health)
  if name=='object/super_backdrop.c':
   # Use the same centered, isotropic projection for every drawable kind.
   start=text.index('    if (rt_widescreen && kind != 3')
   end=text.index('    sprite_grid_wide_strip = 0;',start)
   text=text[:start]+"""    if (rt_widescreen) {
        // Center on the original 384x224 canvas and fill 512 columns.
        sprite_grid_scale = (4.0f/3.0f); sprite_grid_ax = 192.0f; sprite_grid_ay = 112.0f; sprite_grid_scale_all = 1;
        draw_pictures(c, ds, pic, list);
        sprite_grid_scale = 0.0f; sprite_grid_scale_all = 0;
        return;
    }
    sprite_grid_wide_edges = 0;
"""+text[end:]
  if name=='object/draw_kinds.c':
   text=text.replace('#define WIDE_SIDE 48','#define WIDE_SIDE 64')
  if name=='object/sprite.c':
   text=text.replace('static void sprite_anchor(gaddr ds, gaddr sp) {','int alpha_max_sprite_view_shift(gaddr sp);\nstatic void sprite_anchor(gaddr ds, gaddr sp) {')
   anchor='    if (*B(sp + SP_SHAKES) != 0)'
   if text.count(anchor)!=1:raise ValueError('Native scrolling sprite anchor changed')
   text=text.replace(anchor,'    if (rt_widescreen) *H(ds+DS_POS_X)=(uint16_t)(S16(ds+DS_POS_X)+alpha_max_sprite_view_shift(sp));\n'+anchor)
   # The declaration must precede sprite_anchor, not the later classifier block.
   text=text.replace('int alpha_max_sprite_view_shift(gaddr sp);','extern int rt_widescreen;\nint alpha_max_sprite_view_shift(gaddr sp);')
  if name=='object/shapes.c':
   anchor='            qx[i] = to_screen(px + (int32_t)*H(p), sx, ox);'
   if text.count(anchor)!=1:raise ValueError('Native ISM wipe vertex boundary changed')
   text=text.replace(anchor,anchor+'''
            /* A/X/V wipes span the whole 512-column arena. One affine
             * transform preserves joined shape edges and alpha; separate
             * side rectangles would leave slopes and moving letters narrow. */
            if (rt_widescreen) { int32_t d=((int32_t)qx[i]-192)*4;
                qx[i]=(int16_t)(192+(d>=0?d/3:-((-d+2)/3))); }
''')
   text=text.replace('        if (rt_widescreen) { wide_side(c, qx, qy, 0, flags, z); wide_side(c, qx, qy, 1, flags, z); }','')
  if name=='object/sprite_drawers.c':
   text=text.replace('(-48)','(-64)').replace('<= -48','<= -64').replace('432 - end','448 - end').replace('x >= 432','x >= 448').replace('1.25f','(4.0f/3.0f)')
  if name=='object/frame.c':text=text.replace('#define WIDE_MORE 48','#define WIDE_MORE 64')
  if name=='object/mask_layer.c':text=text.replace('tx < -48','tx < -64')
  if name=='object/hud.c':
   text=text.replace('#include "native_layout_adapter.h"','#include "native_layout_adapter.h"\n#include "native_hud_layout.h"\nextern int sprite_grid_hud_health_side;')
   # Relocate whole power-meter assemblies. Keep guest records unchanged so a
   # subsequent 4:3 frame uses the original positions and palette/fill data.
   start=text.index('/* WIDE NATIVE: the 4:3 picture\'s sides on the screen */')
   end=text.index('/* 0x0880E038:',start)
   text=text[:start]+'''/* Bottom-meter records belong to one player as an assembly: frame,
   fill, level labels and decorative end pieces receive the same displacement. */
static int hud_shift(gaddr e) {
    if (!rt_widescreen || e < 0x092E51C0u) return 0;
    switch (e - 0x092E51C0u) {
    case 0x3F4: case 0x434: case 0x474: case 0x4B4: case 0x4F4:
    case 0x534: case 0x574: case 0x5B4: case 0x5F4:
    case 0x2B4: case 0x2F4: return -alpha_max_native_stage_side();
    case 0xA34: case 0xA74: case 0xAB4: case 0xAF4: case 0xB34:
    case 0xB74: case 0xBB4: case 0xBF4: case 0xC34:
    case 0x8F4: case 0x934: return alpha_max_native_stage_side();
    default: return 0;
    }
}

'''+text[end:]
   text=text.replace('(uint16_t)S16(e + E_X);','(uint16_t)(S16(e + E_X) + hud_shift(e));')
   text=text.replace('S16(e + E_X) + S16(e + E_LEFT)','S16(e + E_X) + hud_shift(e) + S16(e + E_LEFT)')
   text=text.replace('    if (rt_widescreen) { sprite_grid_clip_x = 1; hud_sides(&sprite_grid_clip_lo, &sprite_grid_clip_hi); }\n','')
   text=text.replace('    c->r[29] -= 0xF0;', '''    int previous_health_side = sprite_grid_hud_health_side;
    gaddr offset = e - 0x092E51C0u;
    sprite_grid_hud_health_side = rt_widescreen ? (offset == 0x34 ? 2 : offset == 0x234 ? -1 : offset == 0x8B4 ? 1 : 0) : 0;
    c->r[29] -= 0xF0;''')
   text=text.replace('    c->r[29] += 0xF0;','    c->r[29] += 0xF0;\n    sprite_grid_hud_health_side = previous_health_side;')
   anchor='    float sx = F(SCALE_X), sy = F(SCALE_Y), ox = F(OFFSET_X), oy = F(OFFSET_Y);'
   health='''    if (rt_widescreen) {
        gaddr offset = e - 0x092E51C0u;int side = 0;
        if (offset == 0x1B4 || offset == 0x1F4 || offset == 0x274) side = -1;
        if (offset == 0x7F4 || offset == 0x834 || offset == 0x874) side = 1;
        if (side) {
            const int wing = alpha_max_native_stage_side();
            x0 = (int16_t)alpha_max_health_x(x0, side, wing);
            x1 = (int16_t)alpha_max_health_x(x1, side, wing);
        }
    }
'''
   if text.count(anchor)!=1:raise ValueError('Native health fill geometry boundary changed')
   text=text.replace(anchor,health+anchor)
   start=text.index('    if (rt_widescreen) {   /* WIDE NATIVE: cut at')
   end=text.index('    gaddr xy = RECT_XY;',start)
   text=text[:start]+text[end:]
  dest=output/(name.replace('/','_'));dest.write_text(text);sources.append(dest);bindings.append(dict(source=name,sha256=hashlib.sha256(original.read_bytes()).hexdigest(),derived_sha256=hashlib.sha256(dest.read_bytes()).hexdigest()))
 # Pure layout classifiers only. The reference project's option persistence,
 # frame clock and platform runtime do not enter this host.
 original=ROOT/'third_party/a3mx_reference/src/extensions/widescreen.c'
 raw=original.read_text();marker='/* WIDE NATIVE: some screens\' side pieces'
 if raw.count(marker)!=1:raise ValueError('Native layout classifier boundary changed')
 text='#include "native_layout_adapter.h"\n#define RB(a) psp_read8(a)\n#define RH(a) psp_read16(a)\n#define RW(a) psp_read32(a)\n'+raw[raw.index(marker):]
 # The source's 480-column view adds 48 on each side. This collection's
 # 512-column view adds 64; 16-byte vertex strides remain untouched.
 text=text.replace('48.f / scale','64.f / scale').replace('-48','-64')
 text=text.replace('384, 48)','384, 64)').replace('240, 48)','240, 64)')
 text=text.replace('{ -64, 0, 12, 48 }','{ -64, 0, 16, 64 }')
 text=text.replace('? 48 : 0','? 64 : 0').replace('*right = 48;','*right = 64;')
 # Dialogue portraits originally stood 16 pixels inside each source edge.
 text=text.replace('return scale > 0.f ? (int)(64.f / scale + 0.5f) : 0;\n}\nstatic int away_from_middle',
                   'return scale > 0.f ? (int)(80.f / scale + 0.5f) : 0;\n}\nstatic int away_from_middle')
 dest=output/'widescreen_classifiers.c';dest.write_text(text);sources.append(dest)
 bindings.append(dict(source='extensions/widescreen.c: pure classifiers',sha256=hashlib.sha256(original.read_bytes()).hexdigest(),derived_sha256=hashlib.sha256(dest.read_bytes()).hexdigest()))
 original=reference/'object/step.h';text=original.read_text().replace('#include "../decomp.h"','#include "native_layout_adapter.h"')
 dest=output/'step.h';dest.write_text(text)
 bindings.append(dict(source='object/step.h',sha256=hashlib.sha256(original.read_bytes()).hexdigest(),derived_sha256=hashlib.sha256(dest.read_bytes()).hexdigest()))
 addresses.add('08819CFC') # A presentation scope around the original stage drawer.
 addresses.add('0881E320') # The original horizontal fighter-follow camera.
 addresses.add('0881C354') # Previous strip for Guile's wide left margin.
 addresses.update(['08819498','0881C0C8']) # Picture layers use their own camera rates too.
 # Retain the original stage prop animation entry points.
 prop_wrappers=set(re.findall(r'SFA_FUNC_WRAPPED\(([0-9A-F]{8}), stage_object_kind_\d+, widescreen_twins\)',object_text))
 if len(prop_wrappers)!=11:raise ValueError('Original swapping stage prop entry list changed')
 addresses.update(prop_wrappers)
 original_twins=reference.parent/'extensions/widescreen_twins.c'
 bindings.append(dict(source='extensions/widescreen_twins.c: original side and pose contract',sha256=hashlib.sha256(original_twins.read_bytes()).hexdigest()))
 original=reference/'stage/background.c'
 bindings.append(dict(source='stage/background.c: Guile preceding-strip coordinate',sha256=hashlib.sha256(original.read_bytes()).hexdigest()))
 wrappers=['#include "native_layout_adapter.h"','#include "native_stage_view.h"','#include "stage_sprite_follow.h"','#include "scene_contract.h"','#include "native_stage_props.h"','#include "max_video_output.h"','int rt_widescreen;static int force_mode=-1;','void alpha_max_native_layout_mode(int value){force_mode=value;}',
           # GAME's screen numbers are reused by other task-0 entry points.
           # Match the title/attract task as well, so mode-menu screen 2 and
           # story screen 1 retain native 16:9. Intro draws use original AOT.
           'int alpha_max_native_layout_intro(void){return alpha_max_scene_intro(psp_read32(0x08AD8FECu),psp_read16(0x08E75910u),psp_read16(0x08E75914u),psp_read8(0x08E75920u));}',
           'int alpha_max_native_layout_wide(void){int requested=force_mode<0?alpha_max_video_original_wide():force_mode!=0;return requested&&!alpha_max_native_layout_intro();}',
           '''static int is_battle_view(void) {
    return alpha_max_native_layout_wide() && alpha_max_scene_stage(psp_read32(0x08AD8FECu),
        psp_read16(0x08E75910u),psp_read16(0x08E75912u),psp_read16(0x08E75914u));
}
static int live_stage(void) { return (int16_t)psp_read16(0x092E1228u); }
int alpha_max_native_stage_side(void) {
    return is_battle_view() ? alpha_max_retail_wing(live_stage()) : 64;
}
int alpha_max_background_view_shift(void) {
    if(!is_battle_view())return 0;
    return alpha_max_stage_background_shift(live_stage(), (int16_t)psp_read16(0x092E88C2u),
        (int16_t)psp_read16(0x092E88E4u), (int16_t)psp_read16(0x092E88E6u));
}
int alpha_max_battle_view_shift(void) {
    return alpha_max_background_view_shift();
}''',
           '''void psp_original_0881E320(void);
void psp_func_0881E320(void) {
    const gaddr layer=0x092E88A0u;
    if(psp_cpu.r[4]!=layer||!is_battle_view()||psp_read8(0x08B01560u)){
        psp_original_0881E320();
        return;
    }
    const int left=(int16_t)psp_read16(layer+68),right=(int16_t)psp_read16(layer+70);
    if(right<=left){
        psp_original_0881E320();
        return;
    }
    int first,last;
    alpha_max_stage_camera_bounds(live_stage(),left,right,&first,&last);
    psp_write16(layer+68,(uint16_t)first);
    psp_write16(layer+70,(uint16_t)last);
    const int start=(int16_t)psp_read16(layer+34);
    psp_write16(layer+34,(uint16_t)alpha_max_stage_camera_x(start,first,last));
    psp_original_0881E320();
    const int finish=(int16_t)psp_read16(layer+34);
    psp_write16(layer+34,(uint16_t)alpha_max_stage_camera_x(finish,first,last));
    psp_write16(layer+68,(uint16_t)left);
    psp_write16(layer+70,(uint16_t)right);
}''',
           'static int alpha_max_render_layer_shift(gaddr layer,int scenery){int shift=scenery?alpha_max_background_view_shift():alpha_max_battle_view_shift();int plane=(layer-0x092E8800u)/0xA0u,stage=(int16_t)psp_read16(0x092E1228u);if(!shift||layer<0x092E8800u||layer>0x092E8940u||layer!=0x092E8800u+plane*0xA0u||stage<0||stage>=42)return shift;int rate=alpha_max_layer_rate(stage,plane,(int16_t)psp_read16(0x08A09118u+stage*8+plane*2));return alpha_max_scroll_shift((int32_t)psp_read32(layer+16),rate,shift);}',
           'int alpha_max_sprite_view_shift(gaddr sp){unsigned anchor=psp_read8(sp+14);if(anchor>3)return 0;int scenery=is_stage_prop(sp);int result=anchor?alpha_max_render_layer_shift(psp_read32(0x08A04014u+anchor*4u),scenery):0;if(scenery){int shift=alpha_max_background_view_shift();int rate=alpha_max_stage_follow_rate(psp_read8(sp+2),anchor,(int16_t)psp_read16(sp+26),(int32_t)psp_read32(sp+100));result+=alpha_max_position_shift((int32_t)psp_read32(sp+16),rate,shift);}return result;}',
           'static uint32_t alpha_max_picture_offset(gaddr layer){uint32_t saved=psp_read32(0x08E75A04u);int shift=alpha_max_background_view_shift(),delta=alpha_max_render_layer_shift(layer,1)-shift;if(shift&&delta){float offset;memcpy(&offset,&saved,4);offset=alpha_max_view_offset(offset,delta);uint32_t bits;memcpy(&bits,&offset,4);psp_write32(0x08E75A04u,bits);}return saved;}',
           'uint64_t rt_vblank_count(void){return psp_display_vblanks();}',
           'void rt_call_indirect(Cpu *c,uint32_t addr){uint32_t ra=c->r[31];psp_call_from_host(addr);c->r[31]=ra;}']
 for address in sorted(calls-addresses):wrappers += [f'void f_{address}(Cpu *c){{uint32_t ra=c->r[31];psp_call_from_host(0x{address}u);c->r[31]=ra;}}']
 for address in sorted(addresses):
  if address=='0881E320':continue
  if address in prop_wrappers:
   wrappers += [f'void psp_original_{address}(void);',
    f'void psp_func_{address}(void){{gaddr object=psp_cpu.r[PSP_REG_A0];int slot=stage_prop_slot(object,stage_prop_pool);if(slot>=0&&!psp_read8(object+7))stage_prop_active&=(uint16_t)~(1u<<slot);psp_original_{address}();if(slot>=0)stage_prop_draw(object,slot);}}']
  elif address in ['08819498','0881C0C8']:
   wrappers += [f'void psp_original_{address}(void);',f'void psp_func_{address}(void){{rt_widescreen=alpha_max_native_layout_wide();uint32_t saved=alpha_max_picture_offset(psp_cpu.r[4]);psp_original_{address}();psp_write32(0x08E75A04u,saved);}}']
  elif address=='0881C354':
   wrappers += ['extern gaddr stage_strip_before;','void psp_original_0881C354(void);','void psp_func_0881C354(void){rt_widescreen=alpha_max_native_layout_wide();gaddr keep=stage_strip_before;if(rt_widescreen){gaddr layer=psp_cpu.r[4],map=psp_cpu.r[5];int h=(int16_t)psp_read16(layer+18);unsigned previous=((h>>8)-1)&127u;stage_strip_before=map+(uint32_t)psp_read8(0x08A08BDDu+previous)*64u;}psp_original_0881C354();stage_strip_before=keep;}']
  elif address=='08819CFC':
   wrappers += ['void psp_original_08819CFC(void);','void psp_func_08819CFC(void){rt_widescreen=alpha_max_native_layout_wide();int shift=alpha_max_background_view_shift();uint32_t saved=psp_read32(0x08E75A04u);if(shift){float offset;memcpy(&offset,&saved,4);offset=alpha_max_view_offset(offset,shift);uint32_t bits;memcpy(&bits,&offset,4);psp_write32(0x08E75A04u,bits);}psp_original_08819CFC();if(shift)psp_write32(0x08E75A04u,saved);}']
  else:wrappers += [f'void f_{address}(Cpu*);',f'void psp_original_{address}(void);',f'void psp_func_{address}(void){{rt_widescreen=alpha_max_native_layout_wide();if(!rt_widescreen){{psp_original_{address}();return;}}psp_trace_enter(0x{address}u);f_{address}(&psp_cpu);}}']
 (output/'entry_adapters.c').write_text('\n'.join(wrappers)+'\n');sources.append(output/'entry_adapters.c');changed=[]
 for path in sorted((ROOT/'cache/aot/max').glob('*.c')):
  original=path.read_text();text=original
  for address in addresses:text=text.replace(f'void psp_func_{address}(void) {{',f'void psp_original_{address}(void) {{')
  if text!=original:
   dest=output/path.name;dest.write_text(text);changed.append(dict(original=str(path),derived=str(dest)))
 record=dict(source_bindings=bindings,addresses=sorted(addresses),native_sources=list(map(str,sources)),aot_sources=changed,original_sources_changed=False,logical_widths=[384,512],stage_columns_32=17,stage_columns_16=33,provisional=True)
 (output/'manifest.json').write_text(json.dumps(record,indent=2)+'\n');return record
if __name__=='__main__':print(json.dumps(generate(ROOT/'cache/max/native_layout'),indent=2))
