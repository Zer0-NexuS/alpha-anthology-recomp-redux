#pragma once
#include "native_layout_adapter.h"

enum { stage_prop_bytes=0xC0, stage_prop_count=16 };
static const gaddr stage_prop_pool=0x09514B70u;

static int stage_prop_slot(gaddr object,gaddr pool) {
    if(object<pool)return -1;
    const unsigned offset=object-pool;
    return offset<stage_prop_count*stage_prop_bytes&&offset%stage_prop_bytes==0
        ?(int)(offset/stage_prop_bytes):-1;
}

static int is_stage_prop(gaddr object) {
    return stage_prop_slot(object,stage_prop_pool)>=0;
}
