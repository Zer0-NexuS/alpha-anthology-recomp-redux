#include "max_video_output.h"
#include "max_psp_firmware.h"
#include <psprecomp/hle.h>
#include <psprecomp/render.h>
#include <stdio.h>
#include <string.h>

/* Verified against the supplied ULUS-10062 game in native execution and the
 * pinned original software-GPU oracle. The game draws its 384x224 canvas at
 * x=48 in a 512-stride ABGR5551 render target. The 48-pixel side margins are
 * padding. Wide crops those margins and resizes to the PSP screen; Normal
 * retains them. Neither PSP 480x272 composite is our native host's source. */
enum { GAME_TARGET = 0x04088000u, GAME_STRIDE = 512, GAME_X = 48 };
static int startup_hidden=1;

void alpha_max_video_startup_step(uint32_t address){
    if(!startup_hidden)return;
    if(address==0x0888B4D8u){ // First attract screen after the boot save load.
        startup_hidden=0;
        return;
    }
    if(address!=0x0888BFBCu)return; // Original title's boot save-load state machine.
    const uint32_t task=psp_arg(0);
    const uint32_t result_address=0x09525880u;
    const uint16_t state=psp_read16(task+2);
    if(state==3){
        psp_write16(task+14,1); // Run the original save task immediately.
    }else if(state==4){
        // The original loader has completed by this step. A new profile
        // uses the guest's initialized defaults and proceeds directly.
        const int8_t result=(int8_t)psp_read8(result_address);
        if(result==17&&alpha_max_savedata_missing_only())psp_write8(result_address,0);
        else if(result==2||result>=7){startup_hidden=0;return;}
        psp_write16(task+14,1);
    }
}

int alpha_max_video_startup_hidden(void){return startup_hidden;}

int alpha_max_video_patch_labels(void) {
    startup_hidden=1;
    const uint32_t address=0x089FF8B4u;char label[5];
    if(psp_mem_read_block(label,address,sizeof label))return -1;
    if(memcmp(label,"16:9 ",5)&&memcmp(label,"WIDE ",5))return -1;
    const uint32_t loading_address=0x089FD0F0u;
    static const char original_loading[]="NOW LOADING...";
    char loading[sizeof original_loading];
    if(psp_mem_read_block(loading,loading_address,sizeof loading))return -1;
    if(memcmp(loading,original_loading,sizeof loading)&&
       (loading[0]||memcmp(loading+1,original_loading+1,sizeof loading-1)))return -1;
    if(psp_mem_write_block(address,"16:9 ",5))return -1;
    /* This string is queued only by the first five boot screens. An empty
       request retains the original loader, fades, frame timing and save UI;
       it emits no startup loading glyphs. No draw hook or pixel filter. */
    return psp_mem_write_block(loading_address,"",1);
}

int alpha_max_video_read(uint32_t *pixels, size_t capacity) {
    if (!pixels || capacity < (size_t)ALPHA_MAX_WIDTH * ALPHA_MAX_HEIGHT ||
        !psp_display_framebuffer()) return -1;
    for (unsigned y = 0; y < ALPHA_MAX_HEIGHT; ++y) {
        uint32_t row = GAME_TARGET + (y * GAME_STRIDE + GAME_X) * 2u;
        for (unsigned x = 0; x < ALPHA_MAX_WIDTH; ++x)
            pixels[y * ALPHA_MAX_WIDTH + x] =
                psp_color_expand(psp_read16(row + x * 2u), PSP_TPSM_5551) | 0xFF000000u;
    }
    return 0;
}

int alpha_max_video_capture(const char *path) {
    static uint32_t pixels[ALPHA_MAX_WIDTH * ALPHA_MAX_HEIGHT];
    if (!path || alpha_max_video_read(pixels, sizeof pixels / sizeof *pixels)) return -1;
    FILE *file = fopen(path, "wb");
    if (!file) return -1;
    int failed = fprintf(file, "P6\n%d %d\n255\n", ALPHA_MAX_WIDTH, ALPHA_MAX_HEIGHT) < 0;
    for (size_t i = 0; i < sizeof pixels / sizeof *pixels && !failed; ++i) {
        const uint8_t rgb[] = {(uint8_t)pixels[i], (uint8_t)(pixels[i] >> 8), (uint8_t)(pixels[i] >> 16)};
        failed = fwrite(rgb, 1, sizeof rgb, file) != sizeof rgb;
    }
    if (fclose(file)) failed = 1;
    return failed ? -1 : 0;
}

int alpha_max_video_original_wide(void) {
    return psp_read16(0x08A058F8u) != 0;
}
void alpha_max_video_set_original_wide(int wide) {
    /* The original current and saved copies; corroborated by supplied A3MX
     * v0.102.5 src/extensions/widescreen.c. Keep both halfwords coherent. */
    psp_write16(0x08A058F8u, wide != 0);
    psp_write16(0x08A05902u, wide != 0);
}
