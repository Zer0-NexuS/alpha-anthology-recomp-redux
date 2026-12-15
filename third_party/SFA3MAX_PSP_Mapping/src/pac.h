#ifndef MAXDC_PAC_H
#define MAXDC_PAC_H
#include <stdint.h>
#include <stddef.h>
#include <stdio.h>

#define MAXDC_PAC_LIMIT 255u
typedef struct { uint32_t tag, offset, size; } maxdc_pac_member;
typedef struct {
    uint32_t count, file_size;
    maxdc_pac_member members[MAXDC_PAC_LIMIT];
} maxdc_pac;

/* Numeric tags are preserved. Payload semantics and pixel codecs are separate. */
int maxdc_pac_open(FILE *fp, maxdc_pac *pac);
int maxdc_pac_read(FILE *fp, const maxdc_pac *pac, uint32_t index,
                   uint32_t offset, void *output, size_t size);
#endif
