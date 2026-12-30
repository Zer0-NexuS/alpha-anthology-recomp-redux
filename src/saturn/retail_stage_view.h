#pragma once
#include "battle_layout.h"

typedef struct {
    uint32_t stage;
    uint16_t first, last;
} alpha_saturn_stage_view;

// Full-width camera bounds derived from the original stage cells.
static const alpha_saturn_stage_view alpha_saturn_stage_views[] = {
    {0xc13d5745u, 496, 500}, // Ryu
    {0xe95fdf96u, 336, 468}, // E. Honda
    {0xd9b3d3d2u, 336, 560}, // Blanka
    {0x2e7bc09du, 396, 504}, // Chun-Li
    {0x1f1cc7cbu, 376, 536}, // Dhalsim
    {0xe0cbcf19u, 344, 532}, // Sagat
    {0x1bfdea7bu, 420, 468}, // Cammy
    {0x71d9ce8fu, 372, 528}, // Charlie
    {0x543fd016u, 336, 560}, // Akuma/Evil Ryu: terrain bounds; distant ceiling moves independently
    {0x1da530b5u, 352, 560}, // Adon
    {0x51db7208u, 336, 400}, // Gen
    {0x67cf3548u, 432, 472}, // Birdie
    {0x0bb64f29u, 360, 560}, // Guy
    {0xc443cb9eu, 380, 560}, // Rolento
    {0x62b7537du, 336, 550}, // Sodom's joined scenery ends at source column 982
    {0x5e54a958u, 336, 444}, // Dan
    {0x771b45cbu, 348, 552}, // Karin
    {0x65ee8104u, 336, 552}, // Sakura
    {0x80562523u, 336, 416}, // Rose
    {0x713375efu, 388, 560}, // Dee Jay
    {0x4c88c0adu, 336, 472}, // Guile
    {0xd4bb1602u, 384, 560}, // Ship deck variant
};

static inline uint32_t alpha_saturn_stage_fingerprint(const saturn *s) {
    uint32_t h=2166136261u;
    for(unsigned i=0;i<64;++i)h=(h^s->wram_h[0xb0000+i])*16777619u;
    return h;
}

static inline const alpha_saturn_stage_view *alpha_saturn_retail_stage(const saturn *s,unsigned width) {
    if(!alpha_saturn_battle_scene(s,width))return 0;
    uint32_t stage=alpha_saturn_stage_fingerprint(s);
    for(unsigned i=0;i<sizeof(alpha_saturn_stage_views)/sizeof(alpha_saturn_stage_views[0]);++i)
        if(alpha_saturn_stage_views[i].stage==stage)return &alpha_saturn_stage_views[i];
    return 0;
}

static inline void alpha_saturn_retail_camera(const saturn *s,unsigned width,unsigned source_width,
                                              int minimum,int maximum,int *left,int *right) {
    const alpha_saturn_stage_view *view=alpha_saturn_retail_stage(s,width);
    const int inset=width>source_width?(int)(width-source_width)/2:0;
    *left=minimum+inset;*right=maximum-inset;
    if(view&&source_width==352&&minimum==256&&maximum==640){
        if(*left<view->first)*left=view->first;
        if(*right>view->last)*right=view->last;
    }
    if(*right<*left)*left=*right=(minimum+maximum)/2;
}
