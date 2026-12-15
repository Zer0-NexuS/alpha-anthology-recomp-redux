/* Original MAX music, full native decodes, buffer guards and API lifetime. */
#include "../src/max_psp_firmware.h"
#include <psprecomp/hle.h>
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <vector>

static uint64_t checks;
#define CHECK(c) do{++checks;if(!(c)){std::fprintf(stderr,"ATRAC check %llu line %d: %s\n",(unsigned long long)checks,__LINE__,#c);std::exit(1);}}while(0)
constexpr uint32_t I=0x08810000,O=0x08A00000,R=0x08804000;
static uint32_t call(uint32_t nid,uint32_t a=0,uint32_t b=0,uint32_t c=0,uint32_t d=0,uint32_t e=0){
    uint32_t args[]{a,b,c,d,e};for(int n=0;n<5;++n)psp_cpu.r[4+n]=args[n];psp_hle_call(nid);return psp_cpu.r[2];
}
static uint32_t u32(const uint8_t*p){return uint32_t(p[0])|(uint32_t(p[1])<<8)|(uint32_t(p[2])<<16)|(uint32_t(p[3])<<24);}
int main(int argc,char **argv){
    CHECK(argc==2);CHECK(psp_mem_init()==0);psp_cpu_reset();psp_hle_init();alpha_max_atrac_register();
    CHECK(call(0x61EB33F5,0)==0x80630005u);CHECK(call(0x9AE849A7,99,R)==0x80630005u);
    std::vector<std::filesystem::path> files;
    for(auto &p:std::filesystem::directory_iterator(argv[1]))if(p.path().extension()==".at3")files.push_back(p.path());
    std::sort(files.begin(),files.end());CHECK(files.size()==51);
    uint64_t totalFrames=0,totalSamples=0,nonzero=0;
    for(auto &path:files){
        std::ifstream f(path,std::ios::binary);std::vector<uint8_t>b{std::istreambuf_iterator<char>(f),{}};CHECK(!b.empty());
        psp_mem_write_block(I,b.data(),b.size());uint32_t samples=0,skip=0;int32_t loopStart=-1,loopEnd=-1;
        for(size_t p=12;p+8<=b.size();){uint32_t n=u32(b.data()+p+4);CHECK(n<=b.size()-p-8);
            if(std::equal(b.begin()+p,b.begin()+p+4,"fact")){samples=u32(b.data()+p+8);skip=u32(b.data()+p+12);}
            if(std::equal(b.begin()+p,b.begin()+p+4,"smpl")&&u32(b.data()+p+36)){
                loopStart=int32_t(u32(b.data()+p+52)-skip);loopEnd=int32_t(u32(b.data()+p+56)-skip);
            }p+=8+n+(n&1u);
        }
        CHECK(samples>0);CHECK(call(0x7A20E7AF,I,b.size())==0);
        CHECK(call(0xA2BBA8BE,0,R,R+4,R+8)==0);CHECK(psp_read32(R)==samples-1);
        CHECK(psp_read32(R+4)==uint32_t(loopStart));CHECK(psp_read32(R+8)==uint32_t(loopEnd));
        CHECK(call(0x9AE849A7,0,R)==0&&psp_read32(R)==~0u);
        CHECK(call(0x83E85EA0,0,R,R+4)==0x80630022u&&psp_read32(R)==0&&psp_read32(R+4)==0);
        uint64_t decoded=0,frames=0;
        do{
            std::memset(psp_mem_ptr(O-16,8192+32),0xA5,8192+32);
            CHECK(call(0x6A8C3CD5,0,O,R,R+4,R+8)==0);uint32_t n=psp_read32(R);CHECK(n>0&&n<=2048);
            if(frames==0)CHECK(n==2048-(skip+0x170)%2048);
            for(unsigned k=0;k<16;++k){CHECK(psp_read8(O-16+k)==0xA5);CHECK(psp_read8(O+n*4+k)==0xA5);}
            for(unsigned k=0;k<n*2;++k)nonzero+=psp_read16(O+k*2)!=0;
            decoded+=n;++frames;CHECK(frames<=5000);
        }while(!psp_read32(R+4));
        CHECK(decoded==samples);CHECK(call(0x6A8C3CD5,0,O,R,R+4,R+8)==0x80630024u);CHECK(psp_read32(R)==0&&psp_read32(R+4)==1);
        CHECK(call(0xE88F759B,0,R)==0&&psp_read32(R)==0);
        CHECK(call(0x61EB33F5,0)==0);CHECK(call(0x61EB33F5,0)==0x80630005u);
        totalFrames+=frames;totalSamples+=decoded;
        std::printf("%s: %llu frames %llu samples\n",path.filename().string().c_str(),(unsigned long long)frames,(unsigned long long)decoded);std::fflush(stdout);
    }
    CHECK(nonzero>100000);uint64_t calls,count,nz;alpha_max_atrac_stats(&calls,&count,&nz);CHECK(calls==totalFrames);CHECK(count==totalSamples);CHECK(nz==nonzero);
    // Slot allocation and failed setup leave existing decoders intact.
    CHECK(call(0x7A20E7AF,I,4)==0x80630011u);
    std::ifstream last(files.front(),std::ios::binary);std::vector<uint8_t> loopFile{std::istreambuf_iterator<char>(last),{}};
    psp_mem_write_block(I,loopFile.data(),loopFile.size());CHECK(call(0x7A20E7AF,I,loopFile.size())==0);CHECK(call(0x7A20E7AF,I,loopFile.size())==1);
    CHECK(call(0x7A20E7AF,I,loopFile.size())==0x80630003u);CHECK(call(0x61EB33F5,1)==0);
    CHECK(call(0xA2BBA8BE,0,R,R+4,R+8)==0);uint32_t end=psp_read32(R),start=psp_read32(R+4);CHECK(start<end);
    CHECK(call(0x868120B5,0,1)==0);uint64_t loopSamples=0;unsigned iterations=0;
    do{CHECK(call(0x6A8C3CD5,0,O,R,R+4,R+8)==0);loopSamples+=psp_read32(R);CHECK(++iterations<5000);}while(!psp_read32(R+4));
    CHECK(loopSamples>end+1);CHECK(call(0x61EB33F5,0)==0);
    std::printf("MAX ATRAC: %llu checks, 51 complete tracks, %llu stereo samples, %llu nonzero components\n",(unsigned long long)checks,(unsigned long long)totalSamples,(unsigned long long)nonzero);
    alpha_max_atrac_register();psp_mem_free();return 0;
}
