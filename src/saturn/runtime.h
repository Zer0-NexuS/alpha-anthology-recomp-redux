#pragma once
#include <stddef.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
typedef struct alpha_saturn_runtime alpha_saturn_runtime;
typedef struct {
 const char *translation_path,*translation_verification_cache;
 void (*progress)(void *,unsigned,const char *);
 void *progress_user;
} alpha_saturn_runtime_options;
typedef struct {
 uint64_t fields,machine_cycles,compiled_main,compiled_sound;
 uint32_t master_pc,slave_pc,sound_pc;
 int halted;
} alpha_saturn_status;
enum {
 ALPHA_SATURN_B=0x0001,ALPHA_SATURN_C=0x0002,ALPHA_SATURN_A=0x0004,
 ALPHA_SATURN_START=0x0008,ALPHA_SATURN_UP=0x0010,ALPHA_SATURN_DOWN=0x0020,
 ALPHA_SATURN_LEFT=0x0040,ALPHA_SATURN_RIGHT=0x0080,ALPHA_SATURN_L=0x0800,
 ALPHA_SATURN_Z=0x1000,ALPHA_SATURN_Y=0x2000,ALPHA_SATURN_X=0x4000,ALPHA_SATURN_R=0x8000
};
alpha_saturn_runtime *alpha_saturn_create(const char *disc_path,const char *bios_path,char *error,size_t error_size);
alpha_saturn_runtime *alpha_saturn_create_with_options(const char *,const char *,const alpha_saturn_runtime_options *,char *,size_t);
void alpha_saturn_destroy(alpha_saturn_runtime *);
/* Advance to the next presentable field; native loading transitions execute
 * without presenting the original loading artwork when that policy is active. */
int alpha_saturn_step(alpha_saturn_runtime *);
/* Advance one paced field and report whether to present its video. The caller
 * drains its original audio whether the field's video is visible or hidden. */
int alpha_saturn_step_paced(alpha_saturn_runtime *,int *present);
int alpha_saturn_pad(alpha_saturn_runtime *,unsigned port,uint16_t buttons);
void alpha_saturn_get_status(const alpha_saturn_runtime *,alpha_saturn_status *);
/* Read-only root/scene/step/substep identity for frame timing records. */
uint32_t alpha_saturn_scene_key(const alpha_saturn_runtime *);
const char *alpha_saturn_error(const alpha_saturn_runtime *);
size_t alpha_saturn_audio(alpha_saturn_runtime *,int16_t *stereo,size_t frames);
/* Original hardware frame, retained for diagnostics and source comparison. */
int alpha_saturn_source_frame(alpha_saturn_runtime *,uint32_t *argb,size_t pixels,int *width,int *height);
/* Configure 384x224 normal or 512x224 wide, including the verified native
 * drawing, player-boundary and meter-placement policies. No bilinear filter. */
int alpha_saturn_screen(alpha_saturn_runtime *,unsigned width);
int alpha_saturn_max_meter(alpha_saturn_runtime *,int enabled);
int alpha_saturn_frame(alpha_saturn_runtime *,uint32_t *argb,size_t pixels,int *width,int *height);
size_t alpha_saturn_backup_size(void);
int alpha_saturn_backup_read(const alpha_saturn_runtime *,void *,size_t);
int alpha_saturn_backup_write(alpha_saturn_runtime *,const void *,size_t);
#ifdef __cplusplus
}
#endif
