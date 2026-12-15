#pragma once
#include "native_view_shift.h"
#include "stage_art_envelopes.h"

static inline int alpha_max_retail_wing(int stage) {
    (void)stage;
    return 64;
}

static inline void alpha_max_stage_camera_bounds(int stage,int left,int right,int *first,int *last) {
    const int wing=alpha_max_retail_wing(stage);
    *first=left+wing;
    *last=right-wing;
    if(stage>=0&&stage<42){
        const int artFirst=alpha_max_stage_envelopes[stage][1][0];
        const int artLast=alpha_max_stage_envelopes[stage][1][1];
        if(artLast-artFirst>=384+2*wing){
            if(*first<artFirst+wing)*first=artFirst+wing;
            if(*last>artLast-384-wing)*last=artLast-384-wing;
        }
        // Original 512-column battle captures expose unpainted cells beyond
        // these limits even when the map's other rows extend further.
        switch(stage){
            case 1: if(*last>494)*last=494; break;
            case 2: case 23: case 36:
                if(*first<370)*first=370;
                if(*last>438)*last=438;
                break;
            case 5: if(*first<384)*first=384; break; // Adon's temple canopy
            case 12: if(*last>505)*last=505; break;
            case 13: if(*last>500)*last=500; break;
            case 22: if(*first<384)*first=384; break; // Cammy's bell tower edge
            case 25:
                if(*first<424)*first=424;
                if(*last>546)*last=546;
                break;
            case 41: if(*last>485)*last=485; break;
        }
    }
    if(*last<*first)*first=*last=left+(right-left)/2;
}

static inline int alpha_max_stage_camera_x(int value,int first,int last) {
    return value<first?first:value>last?last:value;
}

static inline int alpha_max_stage_background_shift(int stage,int camera,int left,int right){
    if(right<=left)return 0;
    int first,last;
    alpha_max_stage_camera_bounds(stage,left,right,&first,&last);
    return camera-alpha_max_stage_camera_x(camera,first,last);
}
