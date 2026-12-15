#include <libchdr/chd.h>
#include <stdint.h>

void *alpha_chd_open(const char *path, int *error) {
    chd_file *file = 0;
    *error = chd_open(path, CHD_OPEN_READ, 0, &file);
    return file;
}

void alpha_chd_info(chd_file *file, uint64_t *logical, uint32_t *hunk, uint32_t *unit) {
    const chd_header *header = chd_get_header(file);
    *logical = header->logicalbytes;
    *hunk = header->hunkbytes;
    *unit = header->unitbytes;
}

int alpha_chd_metadata(chd_file *file, unsigned index, char *text, unsigned limit) {
    return chd_get_metadata(file, CDROM_TRACK_METADATA2_TAG, index, text, limit, 0, 0, 0);
}
