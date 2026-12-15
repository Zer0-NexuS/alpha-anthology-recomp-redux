// Private production-shader review of a captured Dreamcast TA stream.
#include "naomi_compute_device.h"
#include "dream/render/background.h"
#include <iostream>
template<class T>std::vector<T>read(const std::string&p){std::ifstream f(p,std::ios::binary|std::ios::ate);if(!f||f.tellg()<0||std::size_t(f.tellg())%sizeof(T))throw std::runtime_error("Invalid trace file "+p);std::vector<T>v(std::size_t(f.tellg())/sizeof(T));f.seekg(0);f.read(reinterpret_cast<char*>(v.data()),v.size()*sizeof(T));return v;}
int main(int n,char**a)try{
 if(n!=6)throw std::runtime_error("Usage: ta vram regs shader-dir output.rgba");auto ta=read<std::uint32_t>(a[1]),vr=read<std::uint32_t>(a[2]),regs=read<std::uint32_t>(a[3]);if(vr.size()!=2097152||regs.size()!=2048)throw std::runtime_error("Expected Dreamcast8MiB VRAM/registers");
 dream::render::DisplayList list;list.feed_stream(ta.data(),ta.size());dream::render::add_background(list.frame(),regs.data(),reinterpret_cast<const std::uint8_t*>(vr.data()),vr.size()*4);
 alpha::naomi::DrawPacket p;p.video_memory=std::move(vr);std::copy(regs.begin(),regs.end(),p.registers.begin());if(!dream::render::describe_write_framebuffer(p.registers.data(),640,480,p.destination))throw std::runtime_error("Unknown Dreamcast framebuffer");p.width=p.destination.width;p.height=p.destination.height;p.commands=alpha::naomi::prepare_geometry(list.frame(),p.width,p.height);p.tiles=alpha::naomi::prepare_tiles(p.commands,p.width,p.height);
 alpha::naomi::test::ComputeDevice device(std::string(a[4])+"/draw.spv",std::string(a[4])+"/encode.spv");device.submit(p);std::ofstream f(a[5],std::ios::binary);f.write(reinterpret_cast<const char*>(device.pixels.data()),device.pixels.size()*4);std::cout<<p.width<<'x'<<p.height<<" polygons="<<list.frame().polygon_count()<<" commands="<<p.commands.size()<<"\n";
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}
