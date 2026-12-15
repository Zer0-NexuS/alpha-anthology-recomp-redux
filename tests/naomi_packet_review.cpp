// Private replay of captured native packets; never a Windows player backend.
#include "naomi_compute_device.h"
#include "dream/render/framebuffer.h"
#include <iostream>
int main(int argc,char**argv)try{
 if(argc!=5)throw std::runtime_error("Usage: packet-prefix draw.spv encode.spv output.rgba");
 alpha::naomi::DrawPacket p;auto read=[&](const char* suffix,auto& value){std::ifstream f(std::string(argv[1])+suffix,std::ios::binary|std::ios::ate);if(!f||f.tellg()<0)throw std::runtime_error("Missing packet capture");auto n=std::size_t(f.tellg());using T=typename std::remove_reference_t<decltype(value)>::value_type;if(n%sizeof(T))throw std::runtime_error("Misaligned packet capture");if constexpr(requires{value.resize(0);})value.resize(n/sizeof(T));else if(n!=value.size()*sizeof(T))throw std::runtime_error("Invalid packet register size");f.seekg(0);f.read(reinterpret_cast<char*>(value.data()),n);};
 read(".commands",p.commands);read(".vram",p.video_memory);read(".regs",p.registers);read(".tiles",p.tiles);
 if(!dream::render::describe_write_framebuffer(p.registers.data(),640,480,p.destination))throw std::runtime_error("Unsupported target");p.width=p.destination.width;p.height=p.destination.height;
 alpha::naomi::test::ComputeDevice device(argv[2],argv[3]);device.submit(p);std::ofstream out(argv[4],std::ios::binary);out.write(reinterpret_cast<const char*>(device.pixels.data()),device.pixels.size()*4);std::cout<<"Native HLSL packet replay "<<p.width<<'x'<<p.height<<'\n';
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}
