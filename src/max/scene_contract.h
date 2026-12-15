#pragma once
#include <stdint.h>
/* GAME's small state numbers belong to the current task, not to a global
   screen enumeration. Verified through two complete original attract loops. */
static inline int alpha_max_scene_intro(uint32_t task, unsigned screen,
                                        unsigned part, unsigned cue) {
    if(task!=0x0888B398u)return 0;
    if(screen==1)return 1; // CAPCOM/QSound and story
    if(screen!=2)return 0;
    // The opening montage's director cues 0x38/0x39 are the final Ryu
    // punch and the animated logo. Hold the selected aspect to the cut.
    return part==0||(part==1&&cue<0x38);
}
static inline int alpha_max_scene_stage(uint32_t task, unsigned screen,
                                        unsigned step, unsigned part) {
    return (task == 0x088233ECu && step == 2 && part >= 3) ||
           (task == 0x0888B398u && screen == 3 && step == 2 && part == 1);
}
