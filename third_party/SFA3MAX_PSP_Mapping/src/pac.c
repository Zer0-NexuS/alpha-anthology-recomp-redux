#include "pac.h"
#include <limits.h>
#include <string.h>

static uint32_t u32le(const unsigned char *p) {
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 |
           (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

int maxdc_pac_open(FILE *fp, maxdc_pac *pac) {
    unsigned char directory[2048];
    uint64_t next = 2048;
    uint32_t count, i;
    long file_size;
    if (!fp || !pac) return -1;
    memset(pac, 0, sizeof(*pac));
    if (fseek(fp, 0, SEEK_END) || (file_size = ftell(fp)) < 2048 ||
        (uint64_t)file_size > UINT32_MAX || fseek(fp, 0, SEEK_SET) ||
        fread(directory, 1, sizeof(directory), fp) != sizeof(directory)) return -1;
    count = u32le(directory);
    if (!count || count > MAXDC_PAC_LIMIT ||
        (uint64_t)u32le(directory + 4) + 2048 != (uint64_t)file_size) return -2;
    for (i = 0; i < count; ++i) {
        uint32_t size = u32le(directory + 12 + i * 8);
        if (next + size > (uint64_t)file_size) return -2;
        pac->members[i].tag = u32le(directory + 8 + i * 8);
        pac->members[i].offset = (uint32_t)next;
        pac->members[i].size = size;
        next += ((uint64_t)size + 2047) & ~(uint64_t)2047;
    }
    if (next != (uint64_t)file_size) return -2;
    pac->file_size = (uint32_t)file_size;
    pac->count = count;
    return 0;
}

int maxdc_pac_read(FILE *fp, const maxdc_pac *pac, uint32_t index,
                   uint32_t offset, void *output, size_t size) {
    const maxdc_pac_member *m;
    uint64_t start;
    if (!fp || !pac || pac->count > MAXDC_PAC_LIMIT || index >= pac->count ||
        (!output && size)) return -1;
    m = &pac->members[index];
    if (offset > m->size || size > m->size - offset) return -2;
    start = (uint64_t)m->offset + offset;
    if (start > LONG_MAX || start + size > pac->file_size) return -2;
    if (!size) return 0;
    if (fseek(fp, (long)start, SEEK_SET) || fread(output, 1, size, fp) != size) return -3;
    return 0;
}
