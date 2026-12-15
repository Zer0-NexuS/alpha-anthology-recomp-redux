/* Native save ABI, corruption handling and real process-restart persistence. */
#include "../src/max_psp_firmware.h"
#include <psprecomp/hle.h>
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

static unsigned checks;
#define CHECK(c) do{++checks;if(!(c)){std::fprintf(stderr,"savedata check %u line %d: %s\n",checks,__LINE__,#c);std::exit(1);}}while(0)
constexpr uint32_t P=0x08802000,B=0x08810000,F=0x08803000,D=0x08803100,U=0x08803200;
constexpr char sampleMetadata[]="Native MAX persistence fixture";
static uint32_t call(uint32_t nid,uint32_t a=0){psp_cpu.r[4]=a;psp_hle_call(nid);return psp_cpu.r[2];}
static void setup(unsigned mode){
    std::memset(psp_mem_ptr(P,0x600),0,0x600);psp_write32(P,0x600);psp_write32(P+0x30,mode);
    psp_mem_write_block(P+0x3C,"ULUS10062",10);psp_mem_write_block(P+0x4C,"0000",5);psp_mem_write_block(P+0x64,"STFALPH3.SYS",12);
    psp_write32(P+0x74,B);psp_write32(P+0x78,32768);psp_write32(P+0x7C,512);
    psp_mem_write_block(P+0x80,sampleMetadata,sizeof sampleMetadata);
}
static uint32_t transaction(){
    CHECK(call(0x50C4CD57,P)==0);CHECK(call(0x8874DBE0)==1);
    CHECK(call(0x50C4CD57,P)==0x80110001u);CHECK(call(0x8874DBE0)==2);
    CHECK(call(0xD4B95FFB,1)==0);CHECK(call(0x8874DBE0)==3);
    uint32_t result=psp_read32(P+0x1C);CHECK(call(0x9790B33C)==0);
    CHECK(call(0x8874DBE0)==4);CHECK(call(0x8874DBE0)==0);return result;
}
static uint8_t pattern(unsigned i){return uint8_t((i*37+91)^(i>>2));}
static std::vector<char> bytes(const std::filesystem::path &path){std::ifstream f(path,std::ios::binary);return {std::istreambuf_iterator<char>(f),{}};}
static void overwrite(const std::filesystem::path &path,const std::vector<char>&data){std::ofstream f(path,std::ios::binary|std::ios::trunc);f.write(data.data(),data.size());CHECK(bool(f));}
int main(int argc,char **argv){
    CHECK(argc==3);std::filesystem::path fixture=argv[2];CHECK(fixture.filename()=="max_savedata_fixture");
    bool writing=std::string(argv[1])=="write";CHECK(writing||std::string(argv[1])=="read");
    if(writing)std::filesystem::remove_all(fixture);
    CHECK(psp_mem_init()==0);psp_cpu_reset();psp_hle_init();CHECK(alpha_max_savedata_mount(argv[2])==0);alpha_max_savedata_register();
    auto file=fixture/"ms/PSP/SAVEDATA/ULUS100620000/STFALPH3.SYS";
    CHECK(call(0x8874DBE0)==0);CHECK(call(0xD4B95FFB)==0x80110001u);CHECK(call(0x9790B33C)==0x80110001u);
    if(writing){
        setup(0);psp_write8(B,0xA5);CHECK(transaction()==0x80110307u);CHECK(psp_read8(B)==0xA5);
        setup(1);psp_write32(P,0x5FF);CHECK(call(0x50C4CD57,P)==0x80110004u);
        setup(1);for(unsigned i=0;i<512;i++)psp_write8(B+i,uint8_t(i));CHECK(transaction()==0);CHECK(std::filesystem::exists(file));
        for(unsigned i=0;i<512;i++)psp_write8(B+i,pattern(i));CHECK(transaction()==0);
        auto good=bytes(file);CHECK(good.size()==32+0x504+512);
        setup(1);psp_write32(P+0x7C,32769);CHECK(transaction()==0x80110388u);CHECK(bytes(file)==good);
        setup(1);psp_mem_write_block(P+0x4C,"../",4);CHECK(transaction()==0x80110388u);CHECK(bytes(file)==good);
        auto corrupt=good;corrupt.back()^=0x40;overwrite(file,corrupt);
        setup(0);std::memset(psp_mem_ptr(B,512),0xA5,512);CHECK(transaction()==0x80110306u);CHECK(psp_read8(B)==0xA5&&psp_read8(B+511)==0xA5);
        overwrite(file,std::vector<char>(good.begin(),good.end()-1));CHECK(transaction()==0x80110306u);overwrite(file,good);
    }
    setup(0);std::memset(psp_mem_ptr(B,512),0,512);CHECK(transaction()==0);CHECK(psp_read32(P+0x7C)==512);
    for(unsigned i=0;i<512;i++)CHECK(psp_read8(B+i)==pattern(i));
    char metadata[sizeof sampleMetadata];psp_mem_read_block(metadata,P+0x80,sizeof metadata);CHECK(!std::memcmp(metadata,sampleMetadata,sizeof metadata));
    setup(8);psp_write32(P+0x5D0,F);psp_write32(P+0x5D4,D);psp_write32(P+0x5D8,U);
    std::memset(psp_mem_ptr(F,24),0x5A,24);std::memset(psp_mem_ptr(D,68),0,68);std::memset(psp_mem_ptr(U,32),0x5A,32);
    psp_mem_write_block(D,"ULUS10062",10);psp_mem_write_block(D+16,"0000",5);psp_write32(D+64,0xAABBCCDD);
    CHECK(transaction()==0);CHECK(psp_read32(F)==32768);CHECK(psp_read32(F+4)>0);CHECK(psp_read32(F+20)==0x5A5A5A5A);
    CHECK(psp_read32(D+36)>=3);CHECK(psp_read32(D+64)==0xAABBCCDD);CHECK(psp_read32(U)>=3);CHECK(psp_read32(U+28)==0x5A5A5A5A);
    CHECK(psp_mem_bad_access==0);std::printf("MAX savedata %s: %u checks passed\n",writing?"write/replace/corruption":"cold-process reload",checks);
    return 0;
}
