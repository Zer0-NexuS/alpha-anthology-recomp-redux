#ifndef ALPHA_MAX_RUNTIME_H
#define ALPHA_MAX_RUNTIME_H
#include <stddef.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
int alpha_max_runtime_prepare(const uint8_t *image, size_t size, const char *files, const char *save_root);
int alpha_max_runtime_shutdown(void);
#ifdef __cplusplus
}
#endif
#endif
