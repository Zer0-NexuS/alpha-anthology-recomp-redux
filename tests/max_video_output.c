/* Check the native source reader against a real GE VRAM capture. */
#include "../src/max_video_output.h"
#include <psprecomp/hle.h>
#include <stdio.h>
#include <stdlib.h>

static unsigned checks;
#define CHECK(c) do { ++checks; if (!(c)) { fprintf(stderr,"MAX canvas check %u line %d: %s\n",checks,__LINE__,#c); exit(1); } } while (0)
static uint32_t guarded[ALPHA_MAX_WIDTH * ALPHA_MAX_HEIGHT + 2];
static unsigned char raw[PSP_VRAM_SIZE];

int main(int argc, char **argv) {
    CHECK(argc == 3);
    CHECK(psp_mem_init() == 0);
    psp_hle_init();
    CHECK(alpha_max_video_read(guarded + 1, ALPHA_MAX_WIDTH * ALPHA_MAX_HEIGHT) == -1);
    FILE *file = fopen(argv[1], "rb"); CHECK(file);
    CHECK(fread(raw, 1, sizeof raw, file) == sizeof raw);
    CHECK(fgetc(file) == EOF); CHECK(fclose(file) == 0);
    CHECK(psp_mem_write_block(PSP_VRAM_BASE, raw, sizeof raw) == 0);
    psp_cpu.r[PSP_REG_A0] = PSP_VRAM_BASE;
    psp_cpu.r[PSP_REG_A1] = 512;
    psp_cpu.r[PSP_REG_A2] = 1;
    psp_cpu.r[PSP_REG_A3] = 1;
    psp_hle_call(0x289D82FEu);
    guarded[0] = guarded[ALPHA_MAX_WIDTH * ALPHA_MAX_HEIGHT + 1] = 0xDEADBEEFu;
    CHECK(alpha_max_video_read(NULL, ALPHA_MAX_WIDTH * ALPHA_MAX_HEIGHT) == -1);
    CHECK(alpha_max_video_read(guarded + 1, ALPHA_MAX_WIDTH * ALPHA_MAX_HEIGHT - 1) == -1);
    CHECK(alpha_max_video_read(guarded + 1, ALPHA_MAX_WIDTH * ALPHA_MAX_HEIGHT) == 0);
    unsigned nonblack_padding = 0;
    for (unsigned y = 0; y < ALPHA_MAX_HEIGHT; ++y) {
        for (unsigned x = 0; x < 480; ++x) {
            size_t address = 0x88000u + (y * 512u + x) * 2u;
            unsigned pixel = raw[address] | (unsigned)raw[address + 1] << 8;
            if (x < 48 || x >= 432) { nonblack_padding += (pixel & 0x7FFFu) != 0; continue; }
            unsigned r = pixel & 31, g = pixel >> 5 & 31, b = pixel >> 10 & 31;
            uint32_t expected = 0xFF000000u | ((r << 3) | (r >> 2)) |
                (((g << 3) | (g >> 2)) << 8) | (((b << 3) | (b >> 2)) << 16);
            CHECK(guarded[1 + y * ALPHA_MAX_WIDTH + x - 48] == expected);
        }
    }
    CHECK(nonblack_padding == 0);
    CHECK(guarded[0] == 0xDEADBEEFu);
    CHECK(guarded[ALPHA_MAX_WIDTH * ALPHA_MAX_HEIGHT + 1] == 0xDEADBEEFu);
    psp_write8(0x08A058F8u, 0); CHECK(alpha_max_video_original_wide() == 0);
    psp_write8(0x08A058F8u, 1); CHECK(alpha_max_video_original_wide() == 1);
    CHECK(alpha_max_video_capture(argv[2]) == 0);
    printf("MAX canvas: %u checks; exact 384x224 pre-composite source, black padding verified, no resampling, guards intact\n", checks);
    return 0;
}
