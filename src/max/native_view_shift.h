#pragma once
#include <stdint.h>
/* Draw the extra view inside the original stage without moving its physical
 * corners, the game camera, fighter positions or collision state. */
static inline int alpha_max_view_shift(int camera,int left,int right,int wing) {
    if(right<=left||right-left<2*wing||camera<left||camera>right)return 0;
    /* Fit the entire camera path into the visible retail artwork. */
    int64_t span=(int64_t)right-left;
    int64_t numerator=((int64_t)camera*2-left-right)*wing;
    return (int)(numerator>=0?(numerator+span/2)/span:-((-numerator+span/2)/span));
}
/* The stage's near painting and its scenery sprites share one fitted camera.
 * Its authored finite span can end before the physical fighting area. Fit
 * across the entire pan, independently of fighters' unchanged projection;
 * never start an additional movement only inside a corner's last pixels. */
static inline int alpha_max_fitted_background_shift(int camera,int left,int right,int paint_left,int paint_right,int wing) {
    int original=alpha_max_view_shift(camera,left,right,wing);
    if(right<=left||right-left<2*wing||camera<left||camera>right||paint_right-paint_left<384+2*wing)return original;
    int from=left+wing,to=right-wing;
    if(from<paint_left+wing)from=paint_left+wing;
    if(to>paint_right-384-wing)to=paint_right-384-wing;
    if(to<from)return original;
    const int64_t span=(int64_t)right-left;
    const int shown=from+(int)(((int64_t)(camera-left)*(to-from)+span/2)/span);
    return camera-shown;
}
static inline int alpha_max_layer_rate(int stage,int plane,int table_rate) {
    /* These two drawers follow camera travel with lean, rather than their
       nominal table's horizontal parallax rate. Plane 1 is the world plane;
       its adjacent table entry is a vertical rate, never its x rate. */
    if(plane==1||(stage==0x1c&&plane==0)||(stage==4&&plane==2))return 16;
    return table_rate;
}
static inline int64_t alpha_max_fixed_floor(int64_t value) {
    return value>=0?value/65536:-((-value+65535)/65536);
}
/* CPS2 Recomp's FarScroll endpoints, with MAX's original arena limits and
 * 16.16 scroll phase. Round once so a slow plane cannot step backward. */
static inline int alpha_max_far_plane_left(int64_t scroll,int rate,int camera,int left,int right,int wing) {
    const int span=right-left;
    if(span<=0||rate<=0||camera<left||camera>right)return (int)alpha_max_fixed_floor(scroll)-wing;
    const int travel=camera-left;
    const int64_t step=(int64_t)rate*4096;
    const int64_t first=scroll-travel*step;
    const int64_t available=span*step-2*wing*65536;
    return (int)alpha_max_fixed_floor(first+(available<0?available/2:available*travel/span));
}
static inline int alpha_max_scroll_shift(int64_t scroll_fixed,int rate,int view_shift) {
    /* Compare original and projected 16.16 scroll phases. Subpixel phase,
       independent drift and negative coordinates retain native rounding. */
    int64_t projected=scroll_fixed-(int64_t)rate*view_shift*4096;
    return (int)(alpha_max_fixed_floor(scroll_fixed)-alpha_max_fixed_floor(projected));
}
/* Scenery that updates its own screen position has no scrolling anchor.
 * Preserve that position's native fractional phase while projecting only its
 * camera-follow component; its independent animation/drift stays untouched. */
static inline int alpha_max_position_shift(int64_t position_fixed,int rate,int view_shift) {
    return (int)(alpha_max_fixed_floor(position_fixed+(int64_t)rate*view_shift*4096)-alpha_max_fixed_floor(position_fixed));
}
static inline float alpha_max_view_offset(float original,int shift) {
    /* The original drawers round using trunc(offset + .5), including for
       negative offsets. Preserve that rounding while translating by an exact
       integer number of columns. */
    int wanted=(int)(original+.5f)+shift;
    float adjusted=original+(float)shift;
    return adjusted+(float)(wanted-(int)(adjusted+.5f));
}
