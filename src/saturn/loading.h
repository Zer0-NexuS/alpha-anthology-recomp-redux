#pragma once
#include "saturn.h"
typedef struct {
 unsigned enabled,active,fault,screen_enabled,screen_active;
 uint64_t requests,ticks,sectors_budgeted,screen_shows,screen_hides,screen_returns,hidden_fields;
} alpha_saturn_loading_status;
int alpha_saturn_loading_enable(saturn *,int);
int alpha_saturn_loading_hide(saturn *,int);
void alpha_saturn_loading_detach(saturn *);
void alpha_saturn_loading_command(saturn *,unsigned);
unsigned alpha_saturn_loading_quota(saturn *);
uint64_t alpha_saturn_loading_period(const saturn *,uint64_t);
void alpha_saturn_loading_screen(sh2 *,uint32_t,uint16_t);
void alpha_saturn_loading_hidden_field(saturn *);
void alpha_saturn_loading_status_get(const saturn *,alpha_saturn_loading_status *);
void alpha_saturn_loading_frame_begin(saturn *);
void alpha_saturn_loading_scene_pc(sh2 *,uint32_t);
int alpha_saturn_loading_raster_intro(const saturn *);
