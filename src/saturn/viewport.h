#pragma once
#include "saturn.h"
#include "hud_layout.h"
enum { ALPHA_SATURN_VIEWPORT_CULLING=1u,ALPHA_SATURN_VIEWPORT_PLAYER_BOUNDS=2u,ALPHA_SATURN_VIEWPORT_METERS=4u };
enum { ALPHA_SATURN_VIEWPORT_SITE_COUNT=8u };
typedef struct {
 unsigned width,features;int fault;uint32_t fault_pc;int32_t fault_bound;
 uint64_t hits[ALPHA_SATURN_VIEWPORT_SITE_COUNT],adjusted[ALPHA_SATURN_VIEWPORT_SITE_COUNT];
 uint64_t player_hits[2],player_adjusted[2];
 uint64_t meter_components[2],meter_restored;
} alpha_saturn_viewport_status;
int alpha_saturn_viewport_width(saturn *,unsigned);
int alpha_saturn_viewport_features(saturn *,unsigned);
void alpha_saturn_viewport_detach(saturn *);
void alpha_saturn_viewport_status_get(const saturn *,alpha_saturn_viewport_status *);
void alpha_saturn_viewport_compare(sh2 *,uint32_t,uint16_t);
void alpha_saturn_viewport_player(sh2 *,uint32_t,uint16_t);
void alpha_saturn_viewport_camera(sh2 *,uint32_t,uint16_t);
void alpha_saturn_viewport_prepare_field(saturn *);
unsigned alpha_saturn_original_camera_span(const saturn *);
void alpha_saturn_viewport_camera_stats(const saturn *,uint64_t adjusted[2]);
void alpha_saturn_viewport_meter(sh2 *,uint32_t,uint16_t);
int alpha_saturn_viewport_set_max_meter(saturn *,int);
int alpha_saturn_viewport_max_meter(const saturn *);
/* Match the actual VDP1 packet to its verified retail HUD producer. */
unsigned alpha_saturn_viewport_hud_role(const saturn *,const uint8_t packet[32]);
void alpha_saturn_viewport_hud_stats(const saturn *,uint64_t *,uint64_t *,uint64_t roles[10]);
