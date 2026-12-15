#pragma once
#include "../../third_party/publicity-cps2recomp/machine/romset.h"
#include "../../third_party/libchdr/deps/miniz-3.1.1/miniz.h"
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <array>

namespace alpha::publicity {
inline std::vector<uint8_t> file(const std::filesystem::path& path,size_t limit=32*1024*1024){
    std::ifstream f(path,std::ios::binary|std::ios::ate);
    if(!f||f.tellg()<0||uint64_t(f.tellg())>limit)throw std::runtime_error("Missing or invalid Capcom Power System Changer game file");
    std::vector<uint8_t> b(size_t(f.tellg()));f.seekg(0);f.read(reinterpret_cast<char*>(b.data()),b.size());
    if(!f)throw std::runtime_error("Incomplete Capcom Power System Changer game file");return b;
}
inline cps2recomp::RomSet load(const std::filesystem::path& path,bool japan){
    auto data=file(path);mz_zip_archive zip{};
    if(!mz_zip_reader_init_mem(&zip,data.data(),data.size(),0))throw std::runtime_error("Cannot read Capcom Power System Changer game archive");
    struct End{mz_zip_archive& z;~End(){mz_zip_reader_end(&z);}}end{zip};
    auto read=[&](uint32_t crc,size_t bytes){
        for(mz_uint i=0;i<mz_zip_reader_get_num_files(&zip);++i){
            mz_zip_archive_file_stat stat{};
            if(mz_zip_reader_file_stat(&zip,i,&stat)&&stat.m_crc32==crc&&stat.m_uncomp_size==bytes){
                std::vector<uint8_t>b(bytes);
                if(!mz_zip_reader_extract_to_mem(&zip,i,b.data(),b.size(),0)||mz_crc32(0,b.data(),b.size())!=crc)throw std::runtime_error("Corrupt Capcom Power System Changer game content");
                return b;
            }
        }
        throw std::runtime_error(japan?"The game archive is missing Japan / Capcom Power System Changer content":"The game archive is missing USA / Capcom Power System Changer content");
    };
    cps2recomp::RomSet r;r.board.cps1=true;r.board.qsound=false;r.board.cpsChanger=true;
    r.set=japan?"sfzch":"sfach";r.name=japan?"Street Fighter Zero (Japan)":"Street Fighter Alpha: Warriors' Dreams (USA / Capcom Power System Changer)";
    for(uint32_t crc:std::array<uint32_t,4>{japan?0x1140743fu:0x02a1a853u,0x8d9b2480u,0x5435225du,0x806e8f38u}){
        auto b=read(crc,0x80000);for(size_t i=0;i<b.size();i+=2){r.program.push_back(b[i+1]);r.program.push_back(b[i]);}
    }
    r.opcodes=r.program;
    constexpr uint32_t gfx[]={0x0dd53e62,0x94c31e3f,0x9584ac85,0xb983624c,0x2b47b645,0x74fd9fb1,0xbb2c734d,0x454f7868,0x2a7d675e,0xe35546c8,0xf122693a,0x7cf942c8,0x09038c81,0x1aa17391,0x19a5abd6,0x248b3b73};
    r.graphics.resize(0x800000);
    for(unsigned n=0;n<16;++n){auto b=read(gfx[n],0x80000);for(size_t i=0;i<b.size();i+=2){size_t a=(n/4)*0x200000+(i/2)*8+(n%4)*2;r.graphics[a]=b[i];r.graphics[a+1]=b[i+1];}}
    r.soundProgram=read(0xc772628b,0x10000);
    for(uint32_t crc:{0x61022b2du,0x3b5886d5u}){auto b=read(crc,0x20000);r.samples.insert(r.samples.end(),b.begin(),b.end());}
    return r;
}
}
