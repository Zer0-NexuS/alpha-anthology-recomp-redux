#pragma once
#include "saturn.h"
#include "disc.h"
/* PC-native implementations of the system ABI used by this title. No ROM,
 * copied boot state, generated firmware image, or runtime decoder is used. */
#define ALPHA_SATURN_SYSTEM_BASE 0x000f0000u
int alpha_saturn_native_boot(saturn *,disc *,iso_fs *,char *,size_t);
void alpha_saturn_system_detach(saturn *);
int alpha_saturn_system_step(sh2 *);
void alpha_saturn_system_cpu_reset(sh2 *);
int alpha_saturn_skip_movie(sh2 *);
