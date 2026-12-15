/* Direct read-only CHD sector adapter for the development reference.
 * CHD padding/pregap rules cross-checked against libchdr cdrom.h and Ymir
 * loader_chd.cpp at 166a7fd117f3579a198e283cbcfb2f46df9d8a15.
 * No disc expansion, guest-code modification, or chained conversion runtime.
 */
#include "chd_disc.h"
#include <libchdr/chd.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <limits.h>

int alpha_saturn_chd_probe(const char *path){
    if(!path)return 0;
    FILE *input=fopen(path,"rb");if(!input)return 0;
    unsigned char magic[8];size_t count=fread(magic,1,sizeof(magic),input);fclose(input);
    return count==sizeof(magic)&&!memcmp(magic,"MComprHD",sizeof(magic));
}
int alpha_saturn_supported_ip(const saturn_ip *ip){
    return ip&&ip->valid&&!strcmp(ip->product_no,"T-1246G")&&!strcmp(ip->version,"V1.002");
}
typedef struct {
    uint32_t start, span, stored, virtual_pre, offset, frames;
} chd_track_map;
typedef struct {
    chd_file *file;
    uint32_t hunkbytes, cached_hunk;
    uint64_t logical;
    uint8_t *buffer;
    chd_track_map map[DISC_MAX_TRACKS];
} chd_context;

int alpha_saturn_chd_identity(const disc *d,unsigned char out[20]){
    const chd_context *c=d?d->chd_context:NULL;if(!c||!out)return 0;
    memcpy(out,chd_get_header(c->file)->rawsha1,20);unsigned any=0;for(unsigned i=0;i<20;++i)any|=out[i];return any!=0;
}

void alpha_saturn_chd_close(disc *d) {
    chd_context *c = d->chd_context;
    if (!c) return;
    if (c->file) chd_close(c->file);
    free(c->buffer);
    free(c);
    d->chd_context = NULL;
}

int alpha_saturn_chd_open(disc *d, const char *path) {
    chd_context *c = calloc(1, sizeof(*c));
    if (!c) return -1;
    d->chd_context = c;
    chd_error error = chd_open(path, CHD_OPEN_READ, NULL, &c->file);
    if (error) {
        snprintf(d->err, sizeof(d->err), "CHD open: %s", chd_error_string(error));
        goto fail;
    }
    const chd_header *header = chd_get_header(c->file);
    if (header->unitbytes != 2448 || !header->hunkbytes || header->hunkbytes > 16*1024*1024) {
        snprintf(d->err, sizeof(d->err), "Unsupported CHD CD geometry");
        goto fail;
    }
    c->hunkbytes = header->hunkbytes;
    c->logical = header->logicalbytes;
    c->cached_hunk = UINT32_MAX;
    c->buffer = malloc(c->hunkbytes);
    if (!c->buffer) goto fail;
    uint32_t physical = 0, offset = 0;
    for (unsigned i = 0; i < DISC_MAX_TRACKS; ++i) {
        char text[512] = {0}, type[32], subtype[32], pgtype[32], pgsub[32];
        unsigned number, frames, pre, post;
        error = chd_get_metadata(c->file, CDROM_TRACK_METADATA2_TAG, i, text, sizeof(text)-1, NULL, NULL, NULL);
        if (error == CHDERR_METADATA_NOT_FOUND) break;
        if (error || sscanf(text, "TRACK:%u TYPE:%31s SUBTYPE:%31s FRAMES:%u PREGAP:%u PGTYPE:%31s PGSUB:%31s POSTGAP:%u",
                            &number, type, subtype, &frames, &pre, pgtype, pgsub, &post) != 8 ||
            number != i+1 || !frames || frames > 500000 || pre > 10000 || post > 10000) {
            snprintf(d->err, sizeof(d->err), "Unsupported CHD track metadata");
            goto fail;
        }
        disc_track *t = &d->tracks[i];
        chd_track_map *m = &c->map[i];
        if (!strcmp(type, "MODE1_RAW")) t->mode = TRACK_MODE1;
        else if (!strcmp(type, "AUDIO")) t->mode = TRACK_AUDIO;
        else {
            snprintf(d->err, sizeof(d->err), "Unsupported CHD track type: %.31s", type);
            goto fail;
        }
        unsigned vpre = pgtype[0]=='V' ? 0 : pre;
        if ((uint64_t)(offset + frames) * 2448 > c->logical || (pgtype[0]=='V' && pre > frames)) goto fail;
        m->start = physical; m->span = vpre+frames+post; m->stored = offset;
        m->virtual_pre = vpre; m->offset = pre; m->frames = frames;
        t->num = number; t->sector_size = 2352; t->start_lba = physical+pre;
        t->pregap = pre;
        physical += m->span;
        offset += (frames+3)/4*4;
        ++d->ntracks;
    }
    if (!d->ntracks || (uint64_t)offset*2448 != c->logical) {
        snprintf(d->err, sizeof(d->err), "CHD track extents do not cover stored frames");
        goto fail;
    }
    d->total_sectors = physical;
    d->pregap_in_file = 1;
    return 0;
fail:
    if (!d->err[0]) snprintf(d->err, sizeof(d->err), "Invalid CHD extent or allocation failure");
    alpha_saturn_chd_close(d);
    return -1;
}

const disc_track *alpha_saturn_chd_track(const disc *d, uint32_t lba) {
    const chd_context *c = d->chd_context;
    for (int i = 0; i < d->ntracks; ++i)
        if (lba >= c->map[i].start && lba-c->map[i].start < c->map[i].span) return &d->tracks[i];
    return NULL;
}

int alpha_saturn_chd_raw(disc *d, uint32_t lba, void *out2352) {
    chd_context *c = d->chd_context;
    const disc_track *t = alpha_saturn_chd_track(d, lba);
    if (!t) return -1;
    const chd_track_map *m = &c->map[t-d->tracks];
    uint32_t relative = lba-m->start;
    if (relative < m->virtual_pre || relative-m->virtual_pre >= m->frames) {
        memset(out2352, 0, 2352); return 0;
    }
    uint64_t at = (uint64_t)(m->stored+relative-m->virtual_pre)*2448;
    size_t left = 2352;
    uint8_t *out = out2352;
    while (left) {
        uint32_t hunk = at/c->hunkbytes, local = at%c->hunkbytes;
        if (hunk != c->cached_hunk) {
            chd_error error = chd_read(c->file, hunk, c->buffer);
            if (error) {
                snprintf(d->err, sizeof(d->err), "CHD read: %s", chd_error_string(error));
                return -1;
            }
            c->cached_hunk = hunk;
        }
        size_t n = c->hunkbytes-local;
        if (n > left) n = left;
        memcpy(out, c->buffer+local, n);
        out += n; at += n; left -= n;
    }
    /* libchdr stores Red Book PCM in big-endian order. The reference disc
     * ABI consumes little-endian BIN PCM; swap precisely once at this boundary. */
    if (t->mode == TRACK_AUDIO) {
        uint8_t *p = out2352;
        for (unsigned i = 0; i < 2352; i += 2) {uint8_t b=p[i];p[i]=p[i+1];p[i+1]=b;}
    }
    return 0;
}

int alpha_saturn_chd_sector(disc *d, uint32_t lba, void *out2048, track_mode *mode) {
    const disc_track *t = alpha_saturn_chd_track(d, lba);
    if (!t) return -1;
    if (mode) *mode = t->mode;
    if (t->mode == TRACK_AUDIO) return -2;
    uint8_t raw[2352];
    static const uint8_t sync[12] = {0,255,255,255,255,255,255,255,255,255,255,0};
    if (alpha_saturn_chd_raw(d, lba, raw) || memcmp(raw,sync,12) || raw[15]!=1) return -1;
    memcpy(out2048, raw+16, 2048);
    return 0;
}
