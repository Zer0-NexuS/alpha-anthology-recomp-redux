#ifndef ALPHA_MAX_VIDEO_OUTPUT_H
#define ALPHA_MAX_VIDEO_OUTPUT_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

enum { ALPHA_MAX_WIDTH = 384, ALPHA_MAX_HEIGHT = 224 };

/* Read a completed original game canvas, before the PSP screen composite.
 * Call while the native guest owns no concurrent writer. Output is opaque
 * 0xAABBGGRR. There is no resampling, filtering, or HUD rearrangement here. */
int alpha_max_video_read(uint32_t *pixels, size_t capacity);
int alpha_max_video_capture(const char *path);
int alpha_max_video_patch_labels(void);
void alpha_max_video_startup_step(uint32_t address);
int alpha_max_video_startup_hidden(void);

/* Original Screen Setting: 0 = Normal, 1 = Wide. Presentation can follow the
 * game's choice while retaining the same unfiltered 384x224 source canvas. */
int alpha_max_video_original_wide(void);
void alpha_max_video_set_original_wide(int wide);

#ifdef __cplusplus
}
#endif
#endif
