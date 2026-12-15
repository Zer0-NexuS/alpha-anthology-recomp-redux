#pragma once
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
/* Additional firmware services required by the original USA MAX module. */
int alpha_max_firmware_mount(const char *io_root);
void alpha_max_firmware_register(void);
void alpha_max_network_register(void);
int alpha_max_font_prepare(const char *io_root);
int alpha_max_savedata_mount(const char *io_root);
void alpha_max_savedata_register(void);
int alpha_max_savedata_missing_only(void);
void alpha_max_atrac_register(void);
void alpha_max_atrac_stats(uint64_t *calls,uint64_t *samples,uint64_t *nonzero);
#ifdef __cplusplus
}
#endif
