#pragma once
#include "disc.h"
int alpha_saturn_chd_probe(const char *);
int alpha_saturn_supported_ip(const saturn_ip *);
int alpha_saturn_chd_open(disc *, const char *);
void alpha_saturn_chd_close(disc *);
int alpha_saturn_chd_raw(disc *, uint32_t, void *);
int alpha_saturn_chd_sector(disc *, uint32_t, void *, track_mode *);
int alpha_saturn_chd_identity(const disc *,unsigned char[20]);
const disc_track *alpha_saturn_chd_track(const disc *, uint32_t);
