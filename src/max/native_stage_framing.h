/* Frame the farthest stage tile plane at its original pixel scale. CPS2
 * Recomp's far-plane travel uses MAX's own scroll rates and painted bounds.
 * This reads tile-map descriptors; texel decoding remains on the GPU. */
#include "native_stage_view.h"
#include "scene_contract.h"
#ifndef _WIN32
#include <stdio.h>
#endif
typedef struct {
    int active;
    int16_t map_col, x0, to_wrap;
    int cover_width;
} StageFraming;

static int cover_coordinate(int coordinate, int center, int width) {
    const int numerator = (coordinate - center) * 512;
    return center + (numerator >= 0 ? numerator / width : -((-numerator + width - 1) / width));
}

static int stage_plane_rate(int stage,int plane) {
    int rate=S16(0x08A09118u+(uint32_t)stage*8+(uint32_t)plane*2);
    return alpha_max_layer_rate(stage,plane,rate);
}
static int stage_plane_shift(gaddr st,const Grid *g) {
    int stage=S16(FIGHT),kind=S16(st+GRID_KIND);
    if(stage<0||stage>=42||kind<0x70||kind>0xF9)return 0;
    int plane=kind>=0xD0?2:kind>=0xA0?1:0;
    int camera=S16(0x092E88C2u),left=S16(0x092E88E4u),right=S16(0x092E88E6u);
    int shift=alpha_max_stage_background_shift(stage,camera,left,right);
    int scroll=S16(st+GRID_MAP_COL)*g->size-S16(st+GRID_X0);
    uint32_t fraction=*W(0x092E8810u+(uint32_t)plane*0xA0)&65535u;
    return alpha_max_scroll_shift((int64_t)scroll*65536+fraction,stage_plane_rate(stage,plane),shift);
}
static int stage_motion_begin(gaddr st,const Grid *g) {
    int saved=S16(st+GRID_OFS_X);
    if(rt_widescreen&&alpha_max_scene_stage(*W(0x08AD8FECu),S16(GAME),S16(GAME+2),S16(GAME+4))&&
       S16(st+GRID_KIND)>=0x70&&S16(st+GRID_KIND)<=0xF9&&F(SCALE_X)==1.f){
        int shift=alpha_max_stage_background_shift(S16(FIGHT),S16(0x092E88C2u),S16(0x092E88E4u),S16(0x092E88E6u));
        int projected=saved-shift+stage_plane_shift(st,g);
        // Guy, 16:9. The A7 lantern has transparent texels at map x=790.
        // The supporting 0x77 wall ends at 800 (exclusive) in these rows.
        // Keep that wall within nine pixels of the world plane, using the
        // original tile grid and the same fitted camera as the foreground.
        if(S16(FIGHT)==7 && S16(st+GRID_KIND)==0x77 && g->size==16 &&
           S16(st+GRID_COL_BACK)==64 && S16(st+GRID_LINE_STEP)==64){
            const int camera=S16(0x092E88C2u)-shift;
            const int wall=S16(st+GRID_MAP_COL)*16-S16(st+GRID_X0)-projected;
            const int limit=camera+(800-1-790);
            const int first=alpha_max_stage_envelopes[7][0][0]+64;
            const int stop=limit<first?first:limit;
            if(wall>stop)projected+=wall-stop;
        }
        SET16(st+GRID_OFS_X,projected);
    }
    return saved;
}

static StageFraming stage_frame_begin(gaddr st, const Grid *g) {
    StageFraming saved = {0};
    if (!rt_widescreen || S16(st + GRID_KIND) < 0x70 || S16(st + GRID_KIND) > 0xF9 ||
        scene_mirror || scene_oversize) return saved;
    const uint32_t task = *W(0x08AD8FECu);
    if (!alpha_max_scene_stage(task,S16(GAME),S16(GAME+2),S16(GAME+4))) {
        // The VS wipe reveals the live scenery before the fight task advances
        // from part 2 to 3. Fit this map on its first draw. Keep the rest of
        // the presentation (wipe, portraits, props and input) on its own clock.
        const int id = S16(FIGHT), kind = S16(st + GRID_KIND);
        if (task != 0x088233ECu || S16(GAME) != 1 || S16(GAME+2) != 2 ||
            S16(GAME+4) != 2 || id < 0 || id >= 42 ||
            (kind != 0x70 + id && kind != 0xA0 + id && kind != 0xD0 + id) ||
            S16(0x092E88E6u) <= S16(0x092E88E4u)) return saved;
    }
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
    const int width = paint_right-paint_left;
    if (width < 384 || width > 1024) return saved;
    const int wing=alpha_max_retail_wing(stage);
    int offset=S16(st+GRID_OFS_X);
    const int input_h = S16(st + GRID_MAP_COL) * g->size - S16(st + GRID_X0) - offset;
    int corrected=input_h;
    const int camera=S16(0x092E88C2u),left=S16(0x092E88E4u),right=S16(0x092E88E6u);
    if(stage>=0 && stage<42 && plane!=1 && right-left>=128 &&
       camera>=left && camera<=right && F(SCALE_X)==1.f){
        const int rate=stage_plane_rate(stage,plane);
        if(rate>0){
            const int start=S16(0x08A08FC8u+(uint32_t)stage*8+(uint32_t)plane*2);
            const int origin=S16(0x092E88AAu);
            const int64_t expected=(int64_t)start*65536+(int64_t)rate*(camera-origin)*4096;
            const int64_t map_span=1024*65536;
            const uint32_t phase=*W(0x092E8810u+(uint32_t)plane*0xA0)&65535u;
            const int64_t original=(int64_t)(input_h+stage_plane_shift(st,g))*65536+phase;
            int64_t drift=(original-expected)%map_span;
            if(drift>map_span/2)drift-=map_span;
            if(drift< -map_span/2)drift+=map_span;
            corrected=alpha_max_far_plane_left(expected+drift,rate,camera,left,right,wing)+wing;
        }
    }
    int cover_width=0;
    // Windows into the far plane. Start and end are unscaled map
    // coordinates. Keep the existing uniform projection and camera stops.
    int from=0,to=0,view=0;
    if(stage==0 && kind==0x70 && g->size==16 && first==0 && last==30){
        from=75; to=80; view=384;
    }else if(stage==11 && kind==0x7B && g->size==16 && first==2 && last==29){
        from=37; to=67; view=407;
    }else if(stage==25 && kind==0x89 && g->size==16 && first==25 && last==54){
        from=404; to=420; view=440;
    }else if((stage==13||stage==41) && kind==0xD0+stage && g->size==32 && first==9 && last==27){
        from=paint_left; to=400; view=496;
    }else if(stage==12 && kind==0xDC && g->size==32 && first==12 && last==28){
        from=399; to=465; view=432;
    }else if(stage==1 && kind==0x71 && g->size==16 && first==24 && last==60){
        from=384; to=446; view=480;
    }else if(stage==17 && kind==0xE1 && g->size==32 && first==8 && last==26){
        from=364; to=384; view=448;
    }else if(stage==7 && kind==0xD7 && g->size==32 && first==9 && last==30){
        from=339; to=464; view=512;
    }else if(stage==3 && kind==0x73 && g->size==16 && first==20 && last==59){
        from=334; to=403; view=512;
    }else if(stage==34 && kind==0x92 && g->size==16 && first==22 && last==57){
        from=352; to=400; view=410;
    }
    if(view && from>=paint_left && to>=from && to+view<=paint_right){
        int begin,end;
        alpha_max_stage_camera_bounds(stage,left,right,&begin,&end);
        const int span=end-begin;
        const int travel=alpha_max_stage_camera_x(camera,begin,end)-begin;
        cover_width=view==512?0:view;
        corrected=from+(view-384)/2+(span>0?(travel*(to-from)+span/2)/span:0);
    }else if(width<384+2*wing){
        corrected=(paint_left+paint_right-384)/2;
        // Hawk's mountain row has tiles only in [32,448). The sky
        // above it is longer. Use a uniform view and track the real camera
        // between the measured endpoints so both rock openings stay painted.
        if(stage==0x23 && kind==0xF3 && g->size==32 && first==0 && last==15){
            int begin,end;
            alpha_max_stage_camera_bounds(stage,left,right,&begin,&end);
            const int span=end-begin;
            const int travel=alpha_max_stage_camera_x(camera,begin,end)-begin;
            cover_width=448;
            const int drift=width-cover_width;
            corrected=paint_left+(cover_width-384)/2+
                      (span>0?(travel*drift+span/2)/span:drift/2);
        }
        // Cammy's building reaches its authored edge at the camera stop.
        // Fit the sky inside its 480 painted columns so its cache cannot
        // bring unrelated tiles into the openings in the building.
        if(plane==0&&(stage==2||stage==23||stage==36||stage==22))cover_width=width;
        if(plane==0&&(stage==0||stage==15)){
            // Ryu's sunset and the temple have less painted sky than the view.
            // Keep the arena's travel and use four pixels of original sky drift.
            const int drift=4;
            int first,last;
            alpha_max_stage_camera_bounds(stage,left,right,&first,&last);
            const int progress=alpha_max_stage_camera_x(camera,first,last)-first;
            cover_width=width-drift;
            if(last>first)corrected+=progress*drift/(last-first)-drift/2;
        }
    }
    else{
        if(corrected<paint_left+wing)corrected=paint_left+wing;
        if(corrected>paint_right-384-wing)corrected=paint_right-384-wing;
    }
#ifndef _WIN32
    if(getenv("MAX_STAGE_FRAME_TRACE")&&psp_display_vblanks()%100==0){
        fprintf(stderr,"MAX_STAGE_FRAME field=%llu stage=%d kind=%X size=%d first=%d last=%d width=%d offset=%d original=%d corrected=%d camera=%d limits=%d,%d origin=%d start=%d rate=%d map=%08X line=%08X depth=%u\n",
            (unsigned long long)psp_display_vblanks(),stage,kind,g->size,first,last,width,offset,input_h,corrected,camera,left,right,S16(0x092E88AAu),
            S16(0x08A08FC8u+(uint32_t)stage*8+(uint32_t)plane*2),S16(0x08A09118u+(uint32_t)stage*8+(uint32_t)plane*2),map,*W(st+GRID_LINE),column);
    }
#endif
    corrected+=offset;
    int col = corrected / g->size;
    saved = (StageFraming){1,S16(st + GRID_MAP_COL),S16(st + GRID_X0),S16(st + GRID_COLS_TO_WRAP),cover_width};
    *W(st + GRID_LINE) += (uint32_t)((col - saved.map_col) * 4);
    SET16(st + GRID_MAP_COL,col);
    SET16(st + GRID_X0,-(corrected % g->size));
    SET16(st + GRID_COLS_TO_WRAP,saved.to_wrap + saved.map_col - col);
    return saved;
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


/* Retained Source191 Sakura truck underlay; original tile texels only. */
static void stage_truck_shadow(Cpu *c, gaddr st, int top, int bottom,
                               int tex_v, uint32_t flip, float depth) {
    if(!rt_widescreen || S16(FIGHT)!=0x0D || S16(st+GRID_KIND)!=0xAD ||
       *W(st+GRID_ROW)!=10 || flip || bottom-top!=16 ||
       !alpha_max_scene_stage(*W(0x08AD8FECu),S16(GAME),S16(GAME+2),S16(GAME+4)))return;
    const uint32_t word=*W(*W(st+GRID_TILE));
    if(word!=0xC000026Fu && word!=0xC0000325u && word!=0xC0000326u)return;
    const int height=5;
    SET16(QUAD_XY+10,top+height);SET16(QUAD_XY+14,top+height);
    SET16(QUAD_UV+2,tex_v+height);SET16(QUAD_UV+6,tex_v+height);
    SET16(QUAD_UV+10,tex_v+2*height);SET16(QUAD_UV+14,tex_v+2*height);
    CALL3(f_089E1618,QUAD,4,0x80000060u);
    SET16(QUAD_XY+10,bottom);SET16(QUAD_XY+14,bottom);
    SET16(QUAD_UV+2,tex_v);SET16(QUAD_UV+6,tex_v);
    SET16(QUAD_UV+10,tex_v+16);SET16(QUAD_UV+14,tex_v+16);
    memcpy(&c->f[12],&depth,4);
}
