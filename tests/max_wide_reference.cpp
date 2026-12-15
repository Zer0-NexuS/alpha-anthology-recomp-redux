// Private raster reference for native MAX draw commands.
#include "../src/max/native_canvas.h"
#include "../src/max/scene_contract.h"
extern "C" {
#include <psprecomp/hle.h>
#include <psprecomp/mem.h>
#ifdef ALPHA_MAX_NATIVE_LAYOUT
int alpha_max_native_layout_wide(void);
#endif
void alpha_max_gpu_capture_begin(int,const psp_vertex*,int,const psp_draw_state*,uint32_t,unsigned,int);
void alpha_max_gpu_capture_end(void);
}
#include <array>
#include <cstdio>
#include <cstdlib>
#include <vector>

namespace {
uint32_t target;
unsigned stride;
int format;

void setTarget(uint32_t address,uint32_t rowStride,int pixelFormat) {
    target=address&PSP_ADDR_MASK;
    stride=rowStride;
    format=pixelFormat;
    psp_render_software.set_target(address,rowStride,pixelFormat);
}

void draw(int primitive,const psp_vertex* vertices,int count,const psp_draw_state* state) {
    if(count<=0)return;
    // The stage audit warms up the raster before battle. The native game
    // still executes every startup field and keeps its original input timing.
    static const auto rasterStart=[]{
        const char* field=std::getenv("MAX_REFERENCE_RASTER_START");
        return field?std::strtoull(field,nullptr,10):0ull;
    }();
    if(psp_display_vblanks()<rasterStart)return;
#ifdef ALPHA_MAX_NATIVE_LAYOUT
    const bool wide=alpha_max_native_layout_wide()!=0;
#else
    const bool wide=false;
#endif
    const bool battle=wide&&target==alpha::max::gameTarget&&alpha_max_scene_stage(
        psp_read32(0x08AD8FECu),psp_read16(0x08E75910u),
        psp_read16(0x08E75912u),psp_read16(0x08E75914u));
    auto emit=[&](int kind,std::span<psp_vertex> points){
        psp_draw_state settings=*state;
        alpha::max::nativeCanvas(points,settings,target,wide);
        const auto length=static_cast<int>(points.size());
        alpha_max_gpu_capture_begin(kind,points.data(),length,&settings,target,stride,format);
        psp_render_software.draw(kind,points.data(),length,&settings);
        alpha_max_gpu_capture_end();
    };
    const std::span source(vertices,static_cast<unsigned>(count));
    if(!battle)alpha::max::nativeMargins(source,primitive,*state,target,wide,
        [&](int kind,std::span<const psp_vertex> edge){
            std::array<psp_vertex,4> points{};
            std::copy(edge.begin(),edge.end(),points.begin());
            emit(kind,std::span(points).first(edge.size()));
        });
    std::vector<psp_vertex> points(source.begin(),source.end());
    emit(primitive,points);
}

const psp_render_backend backend{
    "native-wide-raster-reference",psp_render_software.init,psp_render_software.shutdown,
    setTarget,draw,psp_render_software.finish,psp_render_software.present
};
}

extern "C" int alpha_max_wide_reference_install(void) {
    return psp_render_install(&backend);
}

extern "C" int alpha_max_wide_reference_capture(const char* path) {
    auto* file=std::fopen(path,"wb");
    if(!file)return -1;
    std::fputs("P6\n512 224\n255\n",file);
    std::array<uint8_t,512*3> row{};
    for(unsigned y=0;y<224;++y){
        for(unsigned x=0;x<512;++x){
            const auto pixel=psp_color_expand(psp_read16(alpha::max::gameTarget+(y*512+x)*2),PSP_TPSM_5551);
            for(unsigned channel=0;channel<3;++channel)row[x*3+channel]=static_cast<uint8_t>(pixel>>(channel*8));
        }
        if(std::fwrite(row.data(),1,row.size(),file)!=row.size()){
            std::fclose(file);
            return -1;
        }
    }
    return std::fclose(file);
}
