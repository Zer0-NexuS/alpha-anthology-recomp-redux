#include "frame_renderer.h"
#include "dream/render/background.h"
#include "dream/render/framebuffer.h"
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <stdexcept>

namespace alpha::naomi {
FrameRenderer::FrameRenderer(dream::pvr::Core& pvr,dream::mem::DcMemory& memory,std::string output)
    :pvr_(pvr),memory_(memory),output_(std::move(output)) {
    if(!context_.create({},false))throw std::runtime_error(context_.error());
    if(!target_.create(context_,640,480))throw std::runtime_error(target_.error());
    renderer_.textures().force_nearest=true;
    if(!renderer_.create(context_,target_.render_pass()))throw std::runtime_error(renderer_.error());
    if(!output_.empty())std::filesystem::create_directories(output_);
    std::fprintf(stderr,"NATIVE_RENDER device=%s internal_filter=nearest diagnostic_raster=640x480\n",
        context_.caps().device_name.c_str());
}

void FrameRenderer::render(const std::vector<std::uint32_t>& stream) {
    // Private deterministic drawing fixtures. These are original command and
    // encoded-memory inputs, never a player rendering fallback.
    if(!output_.empty())if(const auto* wanted=std::getenv("ALPHA_NAOMI_DRAW_CAPTURE_FRAMES")) {
        const std::string list=","+std::string(wanted)+",";
        if(list.find(","+std::to_string(frames+1)+",")!=std::string::npos) {
            const auto prefix=output_+"/input-"+std::to_string(frames+1);
            auto write=[&](const char* suffix,const void* data,std::size_t bytes){
                std::ofstream f(prefix+suffix,std::ios::binary);f.write(static_cast<const char*>(data),bytes);
                if(!f)throw std::runtime_error("NAOMI drawing fixture write failed");
            };
            write(".ta",stream.data(),stream.size()*4);
            write(".regs",pvr_.reg_block(),0x2000);
            write(".vram",memory_.vram(),memory_.vram_size());
        }
    }
    dream::render::DisplayList decoder;
    decoder.feed_stream(stream.data(),stream.size());
    auto& frame=decoder.frame();
    const auto* regs=pvr_.reg_block();
    dream::render::add_background(frame,regs,memory_.vram(),memory_.vram_size());
    if(frame.unknown_parameters||frame.dropped_vertices)
        throw std::runtime_error("unhandled native drawing parameters");
    dream::render::FramebufferInfo destination;
    if(!dream::render::describe_write_framebuffer(regs,640,480,destination))
        throw std::runtime_error("unsupported native framebuffer layout");
    // Preserve the game's own coordinate space. Final 384x224 projection is a
    // separate acceptance item; do not silently resize this startup diagnostic.
    if(target_.width()!=destination.width||target_.height()!=destination.height) {
        renderer_.destroy();target_.destroy();
        if(!target_.create(context_,destination.width,destination.height))throw std::runtime_error(target_.error());
        if(!renderer_.create(context_,target_.render_pass()))throw std::runtime_error(renderer_.error());
    }
    // Correctness baseline: native CPU/DMA can rewrite any texture between
    // submissions. Page-dirty invalidation is a later measured optimisation.
    renderer_.textures().invalidate();
    renderer_.set_memory(memory_.vram(),memory_.vram_size(),regs+0x1000/4,
        static_cast<dream::render::PaletteFormat>(regs[0x108/4]&3));
    dream::render::vk::FrameGeometry geometry;
    geometry.width=static_cast<float>(destination.width);
    geometry.height=static_cast<float>(destination.height);
    geometry.alpha_ref=static_cast<float>(regs[0x11c/4]&255)/255.0f;
    dream::render::describe_fog(regs,geometry.fog);
    // This headless diagnostic uses a software Vulkan driver on a shared host.
    // Permit a bounded ten-second host stall; never advance guest time to hide it.
    if(!target_.render(renderer_,frame,geometry,10'000'000'000ull))throw std::runtime_error(target_.error());
    if(!dream::render::encode_framebuffer(destination,target_.pixels(),target_.width(),target_.height(),
         memory_.vram(),memory_.vram_size()))throw std::runtime_error("native framebuffer writeback failed");
    ++frames;
    if(frames==1||frames%60==0) {
        std::fprintf(stderr,"NATIVE_FRAME frame=%llu words=%zu polygons=%zu vertices=%zu missing_contexts=%llu\n",
            (unsigned long long)frames,stream.size(),frame.polygon_count(),frame.vertices.size(),
            (unsigned long long)pvr_.missing_render_contexts);
        save();
    }
}

void FrameRenderer::save() const {
    if(output_.empty()||!frames)return;
    std::ofstream file(output_+"/latest.rgba",std::ios::binary);
    file.write(reinterpret_cast<const char*>(target_.pixels()),target_.width()*target_.height()*4);
    if(!file)throw std::runtime_error("native frame capture write failed");
    std::ofstream meta(output_+"/latest.json");
    meta<<"{\"width\":"<<target_.width()<<",\"height\":"<<target_.height()<<",\"frame\":"<<frames<<"}\n";
    if(!meta)throw std::runtime_error("native frame metadata write failed");
}
}
