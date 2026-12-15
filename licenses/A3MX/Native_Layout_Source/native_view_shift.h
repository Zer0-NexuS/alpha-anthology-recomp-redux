#pragma once
/* Draw the extra view inside the original stage without moving its physical
 * corners, the game camera, fighter positions or collision state. */
static inline int alpha_max_view_shift(int camera,int left,int right) {
    if(right-left<128||camera<left||camera>right)return 0;
    int shown=camera;
    if(shown<left+64)shown=left+64;
    if(shown>right-64)shown=right-64;
    return camera-shown;
}
static inline float alpha_max_view_offset(float original,int shift) {
    /* The original drawers round using trunc(offset + .5), including for
       negative offsets. Preserve that rounding while translating by an exact
       integer number of columns. */
    int wanted=(int)(original+.5f)+shift;
    float adjusted=original+(float)shift;
    return adjusted+(float)(wanted-(int)(adjusted+.5f));
}
