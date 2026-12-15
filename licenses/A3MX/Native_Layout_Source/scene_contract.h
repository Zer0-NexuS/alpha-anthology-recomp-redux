#pragma once
#include <stdint.h>
/* GAME's small state numbers belong to the current task, not to a global
   screen enumeration. Verified through two complete original attract loops. */
static inline int alpha_max_scene_intro(uint32_t task, unsigned screen) {
    /* 1: CAPCOM/QSound; 2: opening character montage. 3 is an actual
       demonstration fight and 5 is the animated ALPHA MAX title. */
    return task == 0x0888B398u && (screen == 1 || screen == 2);
}
static inline int alpha_max_scene_stage(uint32_t task, unsigned screen,
                                        unsigned step, unsigned part) {
    return (task == 0x088233ECu && step == 2 && part >= 3) ||
           (task == 0x0888B398u && screen == 3 && step == 2 && part == 1);
}
