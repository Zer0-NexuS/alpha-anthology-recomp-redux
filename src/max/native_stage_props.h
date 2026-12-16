#pragma once
#include "native_layout_adapter.h"
#include "scene_contract.h"
#ifndef _WIN32
#include <stdio.h>
#endif

/* In the original viewport the stage can reuse one object for two props.
 * Submit both native looks in wide battles while keeping the original object
 * and its animation state intact. The draw queue needs stable addresses until
 * the end of the frame, so each slot has a separate presentation record. */
enum { stage_prop_bytes=0xC0, stage_prop_count=16 };
static const gaddr stage_prop_pool=0x09514B70u;
static gaddr stage_prop_draw_pool;
static uint16_t stage_prop_active;

static int stage_prop_slot(gaddr object,gaddr pool) {
    if(object<pool)return -1;
    const unsigned offset=object-pool;
    return offset<stage_prop_count*stage_prop_bytes&&offset%stage_prop_bytes==0
        ?(int)(offset/stage_prop_bytes):-1;
}

static int is_stage_prop(gaddr object) {
    return stage_prop_slot(object,stage_prop_pool)>=0||
        (stage_prop_draw_pool&&stage_prop_slot(object,stage_prop_draw_pool)>=0);
}

static void stage_prop_copy_look(gaddr object,unsigned which) {
    const gaddr data=object+96;
    const gaddr animation=data+(which?16u:0u);
    const gaddr placement=data+(which?24u:8u);
    const gaddr layer=data+(which?34u:32u);
    psp_write32(object+28,psp_read32(animation));
    psp_write32(object+74,psp_read32(animation+4));
    psp_write16(object+18,psp_read16(placement));
    psp_write16(object+22,psp_read16(placement+2));
    psp_write8(object+9,psp_read8(layer));
    psp_write8(object+14,psp_read8(layer+1));
    psp_write16(object+24,psp_read16(placement+4));
    psp_write16(object+38,psp_read16(placement+6));
    psp_write8(object+136,which);
}

static void stage_prop_draw(gaddr object, int slot) {
    static const gaddr game=0x08E75910u, battle=0x092E1228u;
    const uint16_t bit=(uint16_t)(1u<<slot);
    if(!alpha_max_native_layout_wide() || !psp_read8(object) || psp_read8(object+7)!=1 ||
       !alpha_max_scene_stage(psp_read32(0x08AD8FECu),psp_read16(game),psp_read16(game+2),psp_read16(game+4))){
        stage_prop_active&=(uint16_t)~bit;
        return;
    }
    if(!stage_prop_draw_pool){
        stage_prop_draw_pool=psp_sysmem_alloc(stage_prop_count*stage_prop_bytes,1);
        if(!stage_prop_draw_pool)return;
    }
    const gaddr view=stage_prop_draw_pool+(unsigned)slot*stage_prop_bytes;
    const unsigned alternate=psp_read8(object+136)==0;
    const Cpu saved=psp_cpu;
    if(!(stage_prop_active&bit)){
        memcpy(guest_ptr(view),guest_ptr(object),stage_prop_bytes);
        memset(guest_ptr(view+44),0,12);
        stage_prop_copy_look(view,alternate);
        stage_prop_active|=bit;
    }else if(psp_read8(view+136)!=alternate){
        stage_prop_copy_look(view,alternate);
    }else if(psp_read8(object+2)==84 || !(psp_read8(battle+37)|psp_read8(battle+52))){
        psp_cpu.r[PSP_REG_A0]=view;
        psp_cpu.r[PSP_REG_RA]=0;
        psp_call_from_host(0x088219B0u);  /* Original object animation. */
    }
    psp_cpu.r[PSP_REG_A0]=view;
    psp_cpu.r[PSP_REG_RA]=0;
    psp_call_from_host(0x088215C4u);  /* Original object draw queue. */
    psp_cpu=saved;
#ifndef _WIN32
    if(getenv("MAX_TRACE_STAGE_PROPS")&&psp_display_vblanks()%12==0)
        fprintf(stderr,"MAX_STAGE_PROP field=%llu stage=%u kind=%u camera=%d original_look=%u alternate_look=%u positions=%d,%d\n",
            (unsigned long long)psp_display_vblanks(),psp_read16(battle),psp_read8(object+2),
            (int16_t)psp_read16(0x092E88C2u),psp_read8(object+136),alternate,
            (int16_t)psp_read16(object+18),(int16_t)psp_read16(view+18));
#endif
}
