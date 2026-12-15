// Rasterize a captured native TA stream, without a window or an emulated CPU.
#include "dream/render/background.h"
#include "dream/render/display_list.h"
#include "dream/render/fog.h"
#include "dream/render/vk/offscreen.h"
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

template<class T> std::vector<T> read(const std::string& path) {
    std::ifstream in(path,std::ios::binary|std::ios::ate);
    if(!in) throw std::runtime_error("cannot open "+path);
    auto size=in.tellg();
    if(size<0||static_cast<std::size_t>(size)%sizeof(T))throw std::runtime_error("invalid size "+path);
    std::vector<T> out(static_cast<std::size_t>(size)/sizeof(T));
    in.seekg(0);in.read(reinterpret_cast<char*>(out.data()),size);
    if(!in)throw std::runtime_error("short read "+path);
    return out;
}

int main(int argc,char**argv) try {
    if(argc!=3)throw std::runtime_error("usage: naomi_render_capture capture-prefix output.rgba");
    const std::string prefix=argv[1];
    auto words=read<std::uint32_t>(prefix+".ta");
    auto vram=read<std::uint8_t>(prefix+".vram");
    auto regs=read<std::uint32_t>(prefix+".regs");
    if(regs.size()!=0x2000/4||vram.size()!=16*1024*1024||words.size()%8)
        throw std::runtime_error("capture geometry/size mismatch");
    dream::render::DisplayList decoder;
    decoder.feed_stream(words.data(),words.size());
    auto& frame=decoder.frame();
    const bool background=dream::render::add_background(frame,regs.data(),vram.data(),vram.size());
    dream::render::vk::Context ctx;
    if(!ctx.create({},false))throw std::runtime_error(ctx.error());
    dream::render::vk::Offscreen target;
    if(!target.create(ctx,640,480))throw std::runtime_error(target.error());
    dream::render::vk::Renderer renderer;
    if(!renderer.create(ctx,target.render_pass()))throw std::runtime_error(renderer.error());
    renderer.set_memory(vram.data(),vram.size(),regs.data()+0x1000/4,
        static_cast<dream::render::PaletteFormat>(regs[0x108/4]&3));
    dream::render::vk::FrameGeometry geometry;
    geometry.alpha_ref=static_cast<float>(regs[0x11c/4]&255)/255.0f;
    dream::render::describe_fog(regs.data(),geometry.fog);
    if(!target.render(renderer,frame,geometry))throw std::runtime_error(target.error());
    std::ofstream out(argv[2],std::ios::binary);
    out.write(reinterpret_cast<const char*>(target.pixels()),640*480*4);
    if(!out)throw std::runtime_error("frame write failed");
    std::cout<<"device="<<ctx.caps().device_name<<" words="<<words.size()
             <<" background="<<background<<" polygons="<<frame.polygon_count()
             <<" vertices="<<frame.vertices.size()<<" sprites="<<frame.sprites
             <<" unknown="<<frame.unknown_parameters<<" dropped="<<frame.dropped_vertices
             <<" drawn="<<renderer.drawn_polygons<<" textured="<<renderer.textured_polygons
             <<" output="<<argv[2]<<"\n";
    return 0;
} catch(const std::exception& e) {std::cerr<<e.what()<<'\n';return 1;}
