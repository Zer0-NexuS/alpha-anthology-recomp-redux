// Private production-geometry / production-HLSL replay. Never a player backend.
#include "naomi_compute_device.h"
#include "../src/naomi/render_mode.h"
#include <iostream>
#include <bit>
#include <cmath>
int main(int argc,char**argv)try{
 if(argc!=5)throw std::runtime_error("packet-prefix shader-dir output-prefix report.json required");
 using namespace alpha::naomi;DrawPacket p;auto read=[&](const char*s,auto&v){std::ifstream f(std::string(argv[1])+s,std::ios::binary|std::ios::ate);if(!f)throw std::runtime_error("Missing packet");using T=typename std::remove_reference_t<decltype(v)>::value_type;auto n=std::size_t(f.tellg());if(n%sizeof(T))throw std::runtime_error("Invalid packet");if constexpr(requires{v.resize(0);})v.resize(n/sizeof(T));else if(n!=v.size()*sizeof(T))throw std::runtime_error("Register size");f.seekg(0);f.read(reinterpret_cast<char*>(v.data()),n);};
 read(".commands",p.commands);read(".tiles",p.tiles);read(".regs",p.registers);read(".vram",p.video_memory);
 if(!dream::render::describe_write_framebuffer(p.registers.data(),640,480,p.destination))throw std::runtime_error("Unsupported target");p.width=p.destination.width;p.height=p.destination.height;
 if(p.width!=640||p.height!=480)throw std::runtime_error("Expected Original target");
 test::ComputeDevice gpu(std::string(argv[2])+"/draw.spv",std::string(argv[2])+"/encode.spv");
 auto save=[&](const char*s){std::ofstream o(std::string(argv[3])+s,std::ios::binary);o.write(reinterpret_cast<const char*>(gpu.pixels.data()),gpu.pixels.size()*4);};
 auto feedback=gpu.submit(p),original=gpu.pixels;save(".Original.rgba");
 DrawPacket full;full.width=fullWidth;full.height=fullHeight;full.destination=p.destination;full.destination.width=fullWidth;full.destination.height=fullHeight;full.video_memory=p.video_memory;full.registers=p.registers;
 full.commands=prepare_full224_geometry(p.commands);full.tiles=prepare_tiles(full.commands,fullWidth,fullHeight);gpu.submit(full);save(".Full224.rgba");
 // Every vertex lands on the requested logical grid before shading. No CPU
 // image resampler or existing640x480 framebuffer is an input to the pass.
 for(auto&c:full.commands)for(unsigned v=0;v<3;++v)for(unsigned n=0;n<2;++n){auto f=std::bit_cast<float>(c[16+v*7+n]);if(f!=std::round(f))throw std::runtime_error("Off-grid vertex");}
 if(gpu.submit(p)!=feedback||gpu.pixels!=original)throw std::runtime_error("Original mode feedback/image changed after resolution switch");
 std::ofstream report(argv[4]);report<<"{\"passed\":true,\"original_size\":[640,480],\"full_size\":[384,224],\"logical_picture_y\":[8,456],\"direct_geometry_raster\":true,\"integer_vertex_grid\":true,\"original_round_trip_pixel_exact\":true,\"original_feedback_round_trip_exact\":true,\"windows_execution\":false}\n";
 std::cout<<"PASS direct384x224 GPU geometry raster and Original round trip\n";
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}
