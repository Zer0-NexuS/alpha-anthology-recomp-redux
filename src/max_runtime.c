#include "max_runtime.h"
#include "max_video_output.h"
#include "max_psp_firmware.h"
#include <psprecomp/hle.h>
#include <psprecomp/render.h>
#include <psprecomp/dispatch.h>
#include <stdio.h>

void psp_recomp_register(void);
int alpha_max_runtime_prepare(const uint8_t *image, size_t size, const char *files, const char *save_root) {
    if (!image || size != 2969492 || !files || !save_root || psp_mem_init()) return -1;
    psp_cpu_reset();
    if (psp_mem_write_block(0x08804000u, image, (uint32_t)size)) return -1;
    /* Apply the same verified startup labels as the native replay before any guest task reads them. */
    if (alpha_max_video_patch_labels()) return -1;
    psp_hle_init();
    psp_render_force_nearest(1);
    psp_io_set_root(files);
    if (alpha_max_firmware_mount(files)) return -1;
    alpha_max_firmware_register();
    if (alpha_max_savedata_mount(save_root)) return -1;
    alpha_max_savedata_register();
    alpha_max_atrac_register();
    if (alpha_max_font_prepare(files)) return -1;
    uint32_t heap_lo = (0x08804000u + 13771796u + 255u) & ~255u;
    if (psp_sysmem_set_range(heap_lo, 0x0A000000u)) return -1;
    uint32_t stack = psp_sysmem_alloc(0x10000, 1);
    if (!stack) return -1;
    const char args[] = "disc0:/PSP_GAME/SYSDIR/EBOOT.BIN";
    psp_mem_write_block(0x08800200u, args, sizeof args);
    psp_write32(0x08800004u, 0x08800100u);
    psp_cpu.r[PSP_REG_K0] = 0x08800000u;
    psp_cpu.r[PSP_REG_SP] = stack + 0x10000u - 16u;
    psp_cpu.r[PSP_REG_A0] = sizeof args;
    psp_cpu.r[PSP_REG_A1] = 0x08800200u;
    psp_recomp_register();
    fprintf(stderr,"MAX native host prepared: %u registrations; internal nearest; original 384x224 source\n",psp_dispatch_count());
    return 0;
}
int alpha_max_runtime_shutdown(void) {
    if (psp_threadman_shutdown()) return -1;
    psp_audio_set_output(NULL, NULL, NULL);
    psp_io_reset();
    psp_mem_free();
    return 0;
}
