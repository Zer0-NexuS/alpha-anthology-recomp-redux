/* Presentation-only framing of the farthest stage tile plane. The original
 * maps contain padding outside the painted scene. Reserve enough painted
 * width for the plane's original parallax travel before fitting the view.
 * Clamping a 512-column view independently froze the narrow backdrops while
 * the foreground kept moving. All near planes and physical corners remain
 * in their original coordinate system.
 * This reads tile-map descriptors only; texel decoding remains on the GPU. */
#include "native_view_shift.h"
#include "scene_contract.h"
#include "stage_art_envelopes.h"
#ifndef _WIN32
#include <stdio.h>
#endif
typedef struct {
    int active, width;
    int16_t map_col, x0, to_wrap;
    uint32_t line;
} StageFraming;

static StageFraming stage_frame_begin(gaddr st, const Grid *g) {
    StageFraming saved = {0};
    if (!rt_widescreen || !alpha_max_scene_stage(*W(0x08AD8FECu),S16(GAME),S16(GAME+2),S16(GAME+4)) ||
        S16(st + GRID_KIND) < 0x70 || S16(st + GRID_KIND) > 0xF9 ||
        scene_mirror || scene_oversize) return saved;
    unsigned column = g->b268 ? (unsigned)S16(st + GRID_DEPTH)
                              : *B(*W(st + GRID_LAYER) + 122);
    if (column > 31 || *H(0x08A03B10u + (column * 2 + 1) * 2) != 5) return saved;
    int cols = S16(st + GRID_COL_BACK), stride = S16(st + GRID_LINE_STEP);
    if (cols != 1024 / g->size || stride != cols) return saved;
    gaddr map = *W(st + (g->b268 ? GRID_BASE : GRID_MAP));
    int first = cols, last = -1;
    for (int row = 0; row < 512 / g->size; ++row)
        for (int col = 0; col < cols; ++col)
            if (*W(map + (uint32_t)((row * stride + col) * 4)) & 0x80000000u) {
                if (col < first) first = col;
                if (col > last) last = col;
            }
    int stage=S16(FIGHT),kind=S16(st+GRID_KIND);
    int plane=kind>=0xD0?2:kind>=0xA0?1:0;
    int paint_left=first*g->size,paint_right=(last+1)*g->size;
    int measured=0;
    if(stage>=0&&stage<42){
        int lo=alpha_max_stage_envelopes[stage][plane][0];
        int hi=alpha_max_stage_envelopes[stage][plane][1];
        if(hi>lo){
            if(paint_left<lo)paint_left=lo;
            if(paint_right>hi)paint_right=hi;
            measured=1;
        }
    }
    /* A complete cyclic map without a finite art envelope must retain its
       original wrap and drift. Clamping it makes its scenery slide back. */
    if(!measured&&first==0&&last==cols-1)return saved;
    int width = paint_right-paint_left;
    if (width < 384 || width > 1024) return saved;
    int offset=S16(st+GRID_OFS_X);
    int h = S16(st + GRID_MAP_COL) * g->size - S16(st + GRID_X0) - offset;
    int input_h=h;
    int camera=S16(0x092E88C2u),left=S16(0x092E88E4u),right=S16(0x092E88E6u);
    if(stage>=0 && stage<42 && right-left>=128 &&
       camera>=left && camera<=right && F(SCALE_X)==1.f){
        int rate=S16(0x08A09118u+(uint32_t)stage*8+(uint32_t)plane*2);
        int start=S16(0x08A08FC8u+(uint32_t)stage*8+(uint32_t)plane*2);
        int origin=S16(0x092E88AAu);
        /* Plane 1's original drawer uses fighters' camera travel. Its table
           entry is zero, not the camera-space origin used by that drawer. */
        if(plane==1)start=origin;
        int travel=right-left-128;
        int pan=(rate*travel+15)/16;
        int fitted=width-pan;
        if(fitted>512)fitted=512;
        if(rate>0 && fitted>=256){
            int shift=alpha_max_view_shift(camera,left,right),shown=camera-shift;
            int delta=rate*(camera-origin);
            int expected=start+(delta>=0?delta/16:-((-delta+15)/16));
            int original_h=h+shift;
            int drift=original_h-expected;
            /* Tile drawers store horizontal scroll modulo 1024. Crossing
               zero is not a 1024-pixel jump in the painting or its drift. */
            drift%=1024;if(drift>512)drift-=1024;if(drift< -512)drift+=1024;
            delta=rate*(shown-(left+right)/2);
            int source_left=(paint_left+paint_right-fitted)/2+
                (delta>=0?delta/16:-((-delta+15)/16))+drift;
            int lo=paint_left,hi=paint_right-fitted;
            if(source_left<lo)source_left=lo;
            if(source_left>hi)source_left=hi;
            h=source_left+64;
            width=fitted;
        }
    }
    int low = paint_left + 64, high = paint_right - 448;
    int corrected = h;
    /* A fitted window may pan through the painting. Do not replace its
       parallax position with the left edge as the earlier fit did. */
    int maximum=paint_right-width+64;
    if(width>=512)maximum=high;
    if(corrected<low)corrected=low;
    if(corrected>maximum)corrected=maximum;
#ifndef _WIN32
    if(getenv("MAX_STAGE_FRAME_TRACE")&&psp_display_vblanks()%100==0){
        fprintf(stderr,"MAX_STAGE_FRAME field=%llu stage=%d kind=%X size=%d first=%d last=%d width=%d offset=%d original=%d corrected=%d camera=%d limits=%d,%d origin=%d start=%d rate=%d map=%08X line=%08X depth=%u\n",
            (unsigned long long)psp_display_vblanks(),stage,kind,g->size,first,last,width,offset,input_h,corrected,camera,left,right,S16(0x092E88AAu),
            S16(0x08A08FC8u+(uint32_t)stage*8+(uint32_t)plane*2),S16(0x08A09118u+(uint32_t)stage*8+(uint32_t)plane*2),map,*W(st+GRID_LINE),column);
    }
#endif
    corrected+=offset;
    int col = corrected / g->size;
    saved = (StageFraming){1,width,S16(st + GRID_MAP_COL),S16(st + GRID_X0),
                          S16(st + GRID_COLS_TO_WRAP),*W(st + GRID_LINE)};
    *W(st + GRID_LINE) += (uint32_t)((col - saved.map_col) * 4);
    SET16(st + GRID_MAP_COL,col);
    SET16(st + GRID_X0,-(corrected % g->size));
    SET16(st + GRID_COLS_TO_WRAP,saved.to_wrap + saved.map_col - col);
    return saved;
}
static int stage_frame_x(int x, int width) {
    if (width >= 512) return x;
    int d = (x + 64) * 512;
    return -64 + (d >= 0 ? d / width : -((-d + width - 1) / width));
}
static void stage_frame_end(gaddr st, StageFraming saved) {
    if (!saved.active) return;
    int column_delta = saved.map_col - S16(st + GRID_MAP_COL);
    SET16(st + GRID_MAP_COL,saved.map_col);
    SET16(st + GRID_X0,saved.x0);
    SET16(st + GRID_COLS_TO_WRAP,saved.to_wrap);
    /* Preserve the drawer's documented row advancement, with its original
       map column rather than the temporary presentation column. */
    *W(st + GRID_LINE) += (uint32_t)(column_delta * 4);
}

/* Some border tiles themselves contain transparent pixels. Continue their
 * inner texel column behind the added margin, then draw the original tiles on
 * top. These are ordinary GPU texture quads; no pixels are read on the CPU.
 * A fitted painting narrower than the view can also expose an unpainted
 * inset inside that view; continue behind that inset as well. 4:3 mode and
 * all nearer planes retain their original draws. */
static void stage_frame_row(Cpu *c, gaddr st, const Grid *g, StageFraming framing) {
    if (!framing.active) return;
    int cols=S16(st+GRID_COL_BACK), first=cols, last=-1;
    gaddr row=*W(st+GRID_LINE)-(uint32_t)(S16(st+GRID_MAP_COL)*4);
    for(int col=0;col<cols;++col)if(*W(row+(uint32_t)col*4)&0x80000000u){
        if(col<first)first=col;last=col;
    }
    if(last<0)return;
    for(int side=0;side<2;++side){
        int col=side?last:first;
        int x=S16(st+GRID_X0)+(col-S16(st+GRID_MAP_COL))*g->size+S16(st+GRID_OFS_X);
        int l=side?stage_frame_x(x,framing.width):-64;
        int r=side?448:stage_frame_x(x+g->size,framing.width);
#ifndef _WIN32
        if(getenv("MAX_STAGE_EDGE_TRACE")&&psp_display_vblanks()%50==0)
            fprintf(stderr,"MAX_STAGE_EDGE frame=%llu stage=%d kind=%X width=%d side=%d row=%u first=%d last=%d candidate=%d,%d scroll=%d offset=%d\n",
                (unsigned long long)psp_display_vblanks(),S16(FIGHT),S16(st+GRID_KIND),framing.width,side,*W(st+GRID_ROW),first,last,l,r,S16(st+GRID_MAP_COL)*g->size-S16(st+GRID_X0),S16(st+GRID_OFS_X));
#endif
        if(framing.width>=512){if(side){if(l<384)l=384;}else if(r>0)r=0;}
        if(l< -64)l=-64;if(r>448)r=448;
        if(l>=r)continue;
        uint32_t word=*W(row+(uint32_t)col*4);
        CALL1(f_089E0EA4,(word>>8)&255);
        int u=(word&15)*16+((side?!(word&0x10000000u):!!(word&0x10000000u))?0:g->size-1);
        int v=word&0xF0,t=S16(st+GRID_TOP),b=S16(st+GRID_BOTTOM);
        if(word&0x20000000u){int swap=t;t=b;b=swap;}
        SET16(QUAD_XY,l);SET16(QUAD_XY+4,r);SET16(QUAD_XY+8,r);SET16(QUAD_XY+12,l);
        SET16(QUAD_XY+2,t);SET16(QUAD_XY+6,t);SET16(QUAD_XY+10,b);SET16(QUAD_XY+14,b);
        for(int i=0;i<4;++i)SET16(QUAD_UV+i*4,u);
        SET16(QUAD_UV+2,v);SET16(QUAD_UV+6,v);SET16(QUAD_UV+10,v+g->size);SET16(QUAD_UV+14,v+g->size);
        unsigned column=g->b268?(unsigned)S16(st+GRID_DEPTH):*B(*W(st+GRID_LAYER)+122);
        float depth=(float)(int32_t)CALL2(f_0880A3C4,1,column);memcpy(&c->f[12],&depth,4);
        CALL3(f_089E1618,QUAD,4,word&0x40000000u?0x80000060u:0x80000020u);
    }
}
