#pragma once
#include "runtime.h"
#include "canvas.h"
#ifdef __cplusplus
extern "C" {
#endif
typedef int (*alpha_saturn_gpu_dispatch)(void *,void *);
int alpha_saturn_gpu_configure(alpha_saturn_runtime *,void *,alpha_saturn_gpu_dispatch);
int alpha_saturn_gpu_present(alpha_saturn_runtime *);
int alpha_saturn_canvas_gpu_configure(alpha_saturn_canvas *,void *,alpha_saturn_gpu_dispatch);
int alpha_saturn_canvas_gpu_flush(alpha_saturn_canvas *,int);
void alpha_saturn_gpu_material_write(saturn *,uint32_t,unsigned);
void alpha_saturn_gpu_framebuffer_read(saturn *,uint32_t,unsigned);
#ifdef __cplusplus
}
#endif
