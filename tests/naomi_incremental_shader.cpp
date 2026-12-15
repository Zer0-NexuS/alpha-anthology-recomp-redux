// Partial raw-resource uploads versus full uploads on the same native shaders.
// Developer reference device only; never Windows GPU/FPS acceptance.
#include "naomi_compute_device.h"
#include "dream/render/background.h"
#include <filesystem>
#include <iostream>
int main(int argc,char**argv)try{
    if(argc!=5)throw std::runtime_error("usage: captures-dir draw.spv encode.spv output-dir");
    std::filesystem::path input=argv[1],out=argv[4];std::filesystem::create_directories(out);
    alpha::naomi::test::ComputeDevice full(argv[2],argv[3]),incremental(argv[2],argv[3]);incremental.incrementalVideo(true);
    std::uint64_t uploaded=0,baseline=0;unsigned cases=0;
    for(unsigned field:{1800,2100,2700,3300,3500}){
        auto prefix=input/("input-"+std::to_string(field));auto stream=alpha::naomi::test::words(prefix.string()+".ta"),regs=alpha::naomi::test::words(prefix.string()+".regs"),vram=alpha::naomi::test::words(prefix.string()+".vram");
        alpha::naomi::DrawPacket p;std::copy_n(regs.data(),p.registers.size(),p.registers.begin());p.video_memory=std::move(vram);
        dream::render::DisplayList decoder;decoder.feed_stream(stream.data(),stream.size());auto& scene=decoder.frame();dream::render::add_background(scene,p.registers.data(),reinterpret_cast<const std::uint8_t*>(p.video_memory.data()),p.video_memory.size()*4);
        if(!dream::render::describe_write_framebuffer(p.registers.data(),640,480,p.destination))throw std::runtime_error("Invalid original target");p.width=p.destination.width;p.height=p.destination.height;
        p.commands=alpha::naomi::prepare_geometry(scene,p.width,p.height);p.tiles=alpha::naomi::prepare_tiles(p.commands,p.width,p.height);
        auto old=full.submit(p),after=incremental.submit(p);
        if(old!=after||full.pixels!=incremental.pixels)throw std::runtime_error("Partial resource upload changed original GPU pixels or feedback");
        uploaded+=incremental.lastUpload.bytes;baseline+=p.video_memory.size()*4;++cases;
        std::ofstream image(out/("field-"+std::to_string(field)+".rgba"),std::ios::binary);image.write(reinterpret_cast<const char*>(incremental.pixels.data()),incremental.pixels.size()*4);
        std::cout<<"UPLOAD_PARITY field="<<field<<" bytes="<<incremental.lastUpload.bytes<<" ranges="<<incremental.lastUpload.ranges<<" pixels_equal=1 feedback_equal=1\n"<<std::flush;
    }
    std::cout<<"{\"passed\":true,\"original_shader_cases\":"<<cases<<",\"full_upload_bytes\":"<<baseline<<",\"incremental_upload_bytes\":"<<uploaded<<",\"pixels_byte_identical\":true,\"feedback_byte_identical\":true,\"windows_gpu_execution\":false,\"performance_test\":false}\n";
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}
