// Replay original-emulator MIE traffic against the direct native adapter.
#include <cstdio>
#include <fstream>
#include <iterator>
#include "jvs.h"

int main(int argc,char** argv) {
    if(argc!=2)return 2;
    try {
        std::ifstream file(argv[1],std::ios::binary);
        if(!file)throw std::runtime_error("missing original packet fixture");
        const std::vector<std::uint8_t> data{std::istreambuf_iterator<char>(file),{}};
        if(data.size()<136||std::memcmp(data.data(),"AJVS0001",8))throw std::runtime_error("fixture header differs");
        alpha::naomi::Jvs io;std::copy_n(data.data()+8,128,io.eeprom.begin());
        std::size_t pos=136,packets=0,mismatches=0,compared=0;
        while(pos<data.size()) {
            if(pos+8>data.size())throw std::runtime_error("truncated fixture lengths");
            std::uint32_t sizes[2];std::memcpy(sizes,data.data()+pos,8);pos+=8;
            if(sizes[0]<4||sizes[0]%4||sizes[1]%4||sizes[0]>65536||sizes[1]>65536||pos+sizes[0]+sizes[1]>data.size())
                throw std::runtime_error("invalid fixture packet");
            std::vector<std::uint32_t> request(sizes[0]/4),out;
            std::memcpy(request.data(),data.data()+pos,sizes[0]);pos+=sizes[0];
            io.raw_handle(request[0],request.data()+1,request.size()-1,out);
            if(out.size()*4!=sizes[1]||std::memcmp(out.data(),data.data()+pos,sizes[1])) {
                if(mismatches<10) {
                    std::fprintf(stderr,"packet=%zu command=%02x subcommand=%02x expected=%u actual=%zu\n",
                        packets,request[0]&255,request.size()>1?request[1]&255:0,sizes[1],out.size()*4);
                    const auto* bytes=reinterpret_cast<const std::uint8_t*>(out.data());
                    for(unsigned i=0;i<std::min<std::size_t>(sizes[1],out.size()*4);++i)
                        if(bytes[i]!=data[pos+i]){std::fprintf(stderr,"first difference byte=%u expected=%02x actual=%02x\n",i,data[pos+i],bytes[i]);break;}
                }
                ++mismatches;
            }
            ++packets;compared+=sizes[1];pos+=sizes[1];
        }
        std::printf("packets=%zu mismatches=%zu reply_bytes=%zu digital_reads=%llu\n",packets,mismatches,compared,(unsigned long long)io.digital_reads);
        return mismatches?1:0;
    } catch(const std::exception& e) {std::fprintf(stderr,"JVS replay failed: %s\n",e.what());return 2;}
}
