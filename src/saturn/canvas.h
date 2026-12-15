#pragma once
#ifdef __cplusplus
extern "C" {
#endif
#include "saturn.h"
#include "vulkan_renderer.h"
typedef struct alpha_saturn_canvas alpha_saturn_canvas;
/* Identity-mode composition boundary. Native viewport transforms follow only
 * after ordered primitive, erase and direct-write mirroring is verified. */
alpha_saturn_canvas *alpha_saturn_canvas_create(saturn *);
void alpha_saturn_canvas_destroy(alpha_saturn_canvas *);
void alpha_saturn_canvas_bind(alpha_saturn_canvas *);
void alpha_saturn_canvas_unbind(alpha_saturn_canvas *);
int alpha_saturn_canvas_matches(const alpha_saturn_canvas *,char *,size_t);
int alpha_saturn_canvas_viewport(alpha_saturn_canvas *,unsigned);
int alpha_saturn_canvas_frame(alpha_saturn_canvas *,uint32_t *,size_t,int *,int *);
void alpha_saturn_canvas_raster(saturn *,uint8_t *,uint8_t *,const saturn_vk_vdp1_op *);
int alpha_saturn_canvas_hud_raster(saturn *,uint8_t *,uint8_t *,const saturn_vk_vdp1_op *,unsigned);
#ifdef __cplusplus
}
#endif
