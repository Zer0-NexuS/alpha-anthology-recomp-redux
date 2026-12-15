#include "../src/max_psp_firmware.h"
#include "../third_party/ppsspp-font/PGF.h"
#include <psprecomp/hle.h>
#include <psprecomp/dispatch.h>
#include <psprecomp/recomp_rt.h>
#include <algorithm>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <cstring>

static unsigned checks,allocations,frees;
#define REQUIRE(c) do{if(!(c)){std::fprintf(stderr,"MAX font line %d: %s\n",__LINE__,#c);std::exit(1);}++checks;}while(0)
static uint32_t call(uint32_t nid,uint32_t a=0,uint32_t b=0,uint32_t c=0,uint32_t d=0){
    psp_cpu.r[PSP_REG_A0]=a;psp_cpu.r[PSP_REG_A1]=b;psp_cpu.r[PSP_REG_A2]=c;psp_cpu.r[PSP_REG_A3]=d;
    psp_hle_call(nid);return psp_cpu.r[PSP_REG_V0];
}
static void allocate(){REQUIRE(psp_cpu.r[PSP_REG_A0]==0x11223344);++allocations;psp_cpu.r[PSP_REG_V0]=psp_sysmem_alloc(psp_cpu.r[PSP_REG_A1],0);}
static void release(){REQUIRE(psp_cpu.r[PSP_REG_A0]==0x11223344);++frees;psp_sysmem_release(psp_cpu.r[PSP_REG_A1]);}
int main(int argc,char **argv){
    if(argc!=2)return 2;
    REQUIRE(!psp_mem_init());psp_cpu_reset();psp_hle_init();REQUIRE(!psp_sysmem_set_range(0x09000000,0x09e00000));
    uint32_t freeBefore=psp_sysmem_free();psp_register(0x08801000,allocate);psp_register(0x08801040,release);
    REQUIRE(!alpha_max_font_prepare(argv[1]));
    std::array<uint32_t,11> params{0x11223344,2,0,0x08801000,0x08801040};
    REQUIRE(!psp_mem_write_block(0x08802000,params.data(),sizeof params));
    psp_cpu.r[PSP_REG_S0]=0xC0FFEE;psp_cpu.r[PSP_REG_GP]=0x08900000;psp_cpu.r[PSP_REG_SP]=0x08810000;
    uint32_t lib=call(0x67F17ED7,0x08802000,0x08803000);
    REQUIRE(lib && psp_read32(0x08803000)==0 && allocations==1);
    REQUIRE(psp_cpu.r[PSP_REG_S0]==0xC0FFEE && psp_cpu.r[PSP_REG_GP]==0x08900000 && psp_cpu.r[PSP_REG_SP]==0x08810000);
    REQUIRE(psp_read32(lib+0x40)==18);
    REQUIRE(call(0x27F6E642,lib,0x08803000)==18 && psp_read32(0x08803000)==0);
    REQUIRE(call(0xBC75D85B,lib,0x08804000,18)==0);
    PGFFontStyle requested{};std::strcpy(requested.fontFileName,"ltn0.pgf");
    REQUIRE(!psp_mem_write_block(0x08806000,&requested,sizeof requested));
    REQUIRE(call(0x099EF33C,lib,0x08806000,0x08803000)==1);
    uint32_t font=call(0xA834319D,lib,1,0,0x08803000);REQUIRE(font==lib+0x4c && allocations==2);
    REQUIRE(call(0xA834319D,lib,1,0,0x08803000)==font && allocations==2);
    uint32_t japanese=call(0xA834319D,lib,0,0,0x08803000);REQUIRE(japanese==font+0x4c && allocations==3);
    REQUIRE(call(0xA834319D,lib,2,0,0x08803000)==0 && psp_read32(0x08803000)==0x80460009);
    REQUIRE(call(0x0DA7535E,font,0x08806400)==0);
    PGFFontInfo info{};REQUIRE(!psp_mem_read_block(&info,0x08806400,sizeof info));
    REQUIRE(info.BPP==4 && info.maxGlyphWidth>0 && info.maxGlyphHeight>0 && !std::strcmp(info.fontStyle.fontFileName,"ltn0.pgf"));
    REQUIRE(call(0xDCC80C2F,font,'A',0x08806800)==0);PGFCharInfo charInfo{};REQUIRE(!psp_mem_read_block(&charInfo,0x08806800,sizeof charInfo));
    REQUIRE(charInfo.bitmapWidth>0 && charInfo.bitmapHeight>0 && charInfo.sfp26AdvanceH>0);
    uint32_t buffers[]{0x08808000,0x0880A000};
    for(unsigned format=0;format<2;++format){
        unsigned stride=format?64:32;auto *bytes=static_cast<unsigned char *>(psp_mem_ptr(buffers[format]-16,64*stride+32));
        REQUIRE(bytes);std::memset(bytes,0xAB,64*stride+32);std::memset(bytes+16,0,64*stride);
        GlyphImage image{};image.pixelFormat=format?PSP_FONT_PIXELFORMAT_8:PSP_FONT_PIXELFORMAT_4;
        image.xPos64=image.yPos64=8*64;image.bufWidth=image.bufHeight=64;image.bytesPerLine=stride;image.bufferPtr=buffers[format];
        REQUIRE(!psp_mem_write_block(0x08807000,&image,sizeof image));
        psp_cpu.r[PSP_REG_T0]=8;psp_cpu.r[PSP_REG_T1]=16;psp_cpu.r[PSP_REG_T2]=16;
        REQUIRE(call(0xCA1E6945,font,'A',0x08807000,8)==0);
        for(unsigned n=0;n<16;++n)REQUIRE(bytes[n]==0xAB && bytes[16+64*stride+n]==0xAB);
    }
    unsigned nonzero=0;
    for(unsigned y=0;y<64;++y)for(unsigned x=0;x<64;++x){
        unsigned four=(psp_read8(buffers[0]+y*32+x/2)>>((x&1)?4:0))&15;
        unsigned eight=psp_read8(buffers[1]+y*64+x);
        REQUIRE(eight==four*17);nonzero+=eight!=0;
        if(x<8||x>=24||y<8||y>=24)REQUIRE(eight==0);
    }
    REQUIRE(nonzero>0);
    REQUIRE(call(0x3AEA8CB6,font)==0 && frees==0);REQUIRE(call(0x3AEA8CB6,font)==0 && frees==1);
    REQUIRE(call(0xDCC80C2F,font,'A',0x08806800)==0x80460003);
    REQUIRE(call(0x574B6FBC,lib)==0 && allocations==frees && psp_sysmem_free()==freeBefore);
    REQUIRE(call(0x27F6E642,lib,0x08803000)==0 && psp_read32(0x08803000)==0x80460002);
    REQUIRE(psp_mem_bad_access==0 && psp_hle_unimplemented_calls()==0 && psp_unimplemented_total()==0);
    std::printf("MAX native fonts: %u ABI/lifecycle/raster checks; 18 original faces; independent 4/8-bit pixel comparison; %u nonzero glyph pixels; allocation callbacks balanced.\n",checks,nonzero);
}
