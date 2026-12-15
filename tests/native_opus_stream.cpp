#include "../src/native_opus_stream.h"
#include <algorithm>
#include <array>
#include <cstring>
#include <fstream>
#include <iostream>
#include <vector>

uint32_t be32(const uint8_t *p){return(uint32_t(p[0])<<24)|(uint32_t(p[1])<<16)|(uint32_t(p[2])<<8)|p[3];}
int main(int argc,char **argv)try{
    if(argc!=3)return 2;
    auto stream=alpha::OpenHyperMusic(argv[1]);
    auto pcm=std::dynamic_pointer_cast<alpha::MusicPcmStream>(stream);
    if(!pcm)throw std::runtime_error("Compact source was not selected");
    std::array<uint8_t,64> head{};stream->read(0,head.data(),head.size());
    if(head[7]!=2)throw std::runtime_error("Compact output is not stereo");
    const unsigned frames=be32(head.data()+12),rate=be32(head.data()+8);
    std::vector<int16_t> decoded(size_t(frames)*2);
    for(unsigned n=0;n<frames;++n)std::copy_n(pcm->pcmFrame(n),2,decoded.data()+size_t(n)*2);
    for(unsigned n:{frames-1,0u,frames/2,frames/3,1u})
        if(std::memcmp(pcm->pcmFrame(n),decoded.data()+size_t(n)*2,4))throw std::runtime_error("Cached/loop PCM differs");
    auto cold=std::dynamic_pointer_cast<alpha::MusicPcmStream>(alpha::OpenHyperMusic(argv[1]));
    if(std::memcmp(cold->pcmFrame(frames-1),decoded.data()+size_t(frames-1)*2,4))throw std::runtime_error("Cold decoder replay differs");
    bool rejected=false;try{pcm->pcmFrame(frames);}catch(const std::exception&){rejected=true;}
    if(!rejected)throw std::runtime_error("Out-of-range PCM frame accepted");
    std::ofstream output(argv[2],std::ios::binary);output.write(reinterpret_cast<const char*>(decoded.data()),decoded.size()*2);
    if(!output)throw std::runtime_error("PCM evidence write failed");
    std::cout<<"OPUS_STREAM_OK frames="<<frames<<" source_rate="<<rate<<" channels=2 cached_loops=5 cold_replay=1 range_rejected=1 resident_bytes="<<stream->resident_bytes()<<'\n';
}catch(const std::exception &e){std::cerr<<e.what()<<'\n';return 1;}
