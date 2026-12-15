#include "../src/max/scene_contract.h"
#include <assert.h>
#include <stdio.h>
int main(void) {
    assert(alpha_max_scene_intro(0x0888B398u,1,0,0));
    assert(alpha_max_scene_intro(0x0888B398u,2,0,0x39));
    assert(alpha_max_scene_intro(0x0888B398u,2,1,0x35));
    assert(!alpha_max_scene_intro(0x0888B398u,2,1,0x38));
    assert(!alpha_max_scene_intro(0x0888B398u,2,1,0x39));
    assert(!alpha_max_scene_intro(0x0888B398u,2,2,0));
    assert(!alpha_max_scene_intro(0x0888B398u,3,0,0));
    assert(!alpha_max_scene_intro(0x0888B398u,5,0,0));
    assert(!alpha_max_scene_intro(0x088233ECu,2,0,0));
    assert(alpha_max_scene_stage(0x088233ECu,0,2,3));
    assert(alpha_max_scene_stage(0x0888B398u,3,2,1));
    assert(!alpha_max_scene_stage(0x0888B398u,2,2,1));
    assert(!alpha_max_scene_stage(0x0888B398u,3,2,2));
    assert(!alpha_max_scene_stage(0x0888B398u,5,2,1));
    assert(!alpha_max_scene_stage(0x088233ECu,0,2,2));
    assert(!alpha_max_scene_stage(0x088BDDA8u,3,2,1));
    puts("{\"passed\":true,\"scene_cases\":16,\"final_shot_and_title_use_requested_aspect\":true,\"title_and_playable_attract_use_requested_aspect\":true}");
}
