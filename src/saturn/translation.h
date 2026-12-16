#pragma once
#include "disc.h"
typedef void (*alpha_translation_progress)(void *,unsigned,const char *);
int alpha_saturn_translation_attach(disc *,const char *,const char *,alpha_translation_progress,void *,char *,size_t);
void alpha_saturn_translation_detach(disc *);
int alpha_saturn_translation_active(const disc *);
const disc_track *alpha_saturn_translation_track(const disc *,uint32_t);
int alpha_saturn_translation_read_raw(disc *,uint32_t,void *);
int alpha_saturn_translation_read_sector(disc *,uint32_t,void *,track_mode *);
/* Original reader is named separately so flattened copies cannot recurse. */
int alpha_saturn_disc_read_raw_original(disc *,uint32_t,void *);

#ifdef ALPHA_SATURN_DIAGNOSTICS
/* Disposable fork only: retain the verified map and replace its raw reader. */
int alpha_saturn_translation_diagnostic_rebind(disc *,const disc *);
#endif
