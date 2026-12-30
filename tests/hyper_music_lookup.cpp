// Boundary/data audit for the actual original Hyper music banks.
#include "../src/hyper_max_music.h"
#include <array>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <vector>

struct Bus {
    unsigned stage=0,actor=0,opponent=0;
    uint16_t Read16(uint32_t at)const {
        if(at!=0xff8100)throw std::runtime_error("Unexpected music stage read");
        return stage*2;
    }
    uint8_t Read8(uint32_t at)const {
        if(at==0xff8517)return actor;
        if(at==0xff8917)return opponent;
        throw std::runtime_error("Unexpected music actor read");
    }
};
struct Cpu {std::array<uint32_t,8>d{},a{};Bus bus;};
static std::vector<unsigned char> read(const char* name){
    std::ifstream in(name,std::ios::binary);
    if(!in)throw std::runtime_error("Missing original music input");
    return {std::istreambuf_iterator<char>(in),{}};
}
int main(int argc,char**argv)try{
    if(argc!=3)return 2;
    const auto program=read(argv[1]),commands=read(argv[2]);
    if(program.size()!=0x400000||commands.size()!=4608*8)throw std::runtime_error("Original music input dimensions differ");
    constexpr std::array stages{0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,21,22,23,24,25,26,27,28,29,32,33,34,35,36,37,38,39};
    unsigned checked=0,unchanged=0;
    Cpu c;c.a[4]=0xff8400;
    for(unsigned id=0;id<128;++id){
        if(alpha::hyper_max_music::added(id))continue;
        c.d[0]=id;c.bus.actor=id;
        if(alpha::hyper_max_music::characterIndex(c)!=id)throw std::runtime_error("Existing fighter music index changed");
        ++unchanged;
    }
    for(unsigned id:{0x26u,0x27u,0x2du,0x2eu})for(unsigned stage:stages)for(unsigned bank:{0u,0x80u,0xa8u,0xd0u})for(unsigned other:{0u,2u,0x26u,0x2du}){
        c.d[0]=id;c.bus={stage,id,other};
        const unsigned index=alpha::hyper_max_music::characterIndex(c);
        if(index>=38)throw std::runtime_error("Added fighter read outside original music bank rows");
        const unsigned at=0xda440+2*(bank+index),command=(program.at(at)<<8)|program.at(at+1);
        if(!command||command>=4608||(commands.at(command*8)&127)!=1||!commands.at(command*8+5))
            throw std::runtime_error("Added fighter selected an empty or non-music command");
        ++checked;
    }
    std::cout<<"HYPER music data lookups="<<checked<<" unchanged_original_indices="<<unchanged<<'\n';
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}
