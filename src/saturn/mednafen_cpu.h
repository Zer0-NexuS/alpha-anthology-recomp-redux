#pragma once
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
struct saturn;
struct alpha_mednafen_stats {uint64_t instructions[2],host_calls[2];};
void alpha_mednafen_detach(struct saturn *);
void alpha_mednafen_capture(void *cpu);
int alpha_mednafen_host_read(struct saturn *,uint32_t,unsigned,uint32_t *);
int alpha_mednafen_host_write(struct saturn *,uint32_t,unsigned,uint32_t);
void alpha_mednafen_stats_get(struct saturn *,struct alpha_mednafen_stats *);
#ifdef __cplusplus
}
#endif
