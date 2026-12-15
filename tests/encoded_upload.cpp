#include "../src/gpu/encoded_upload.h"
#include <chrono>
#include <fstream>
#include <iostream>
#include <stdexcept>
using namespace alpha::gpu;
static unsigned checks=0;
static void check(bool v){++checks;if(!v)throw std::runtime_error("Encoded GPU upload regression");}
static std::vector<std::uint32_t> load(const char* name){std::ifstream f(name,std::ios::binary|std::ios::ate);if(!f||f.tellg()<=0||std::uint64_t(f.tellg())%4)throw std::runtime_error("Invalid original VRAM capture");std::vector<std::uint32_t> v(std::size_t(f.tellg())/4);f.seekg(0);f.read(reinterpret_cast<char*>(v.data()),v.size()*4);return v;}
int main(int argc,char**argv)try{
    EncodedUploadCache cache;std::vector<std::uint32_t> gpu(2051),source(2051,0);
    auto send=[&](unsigned first,unsigned words,const auto* p){check(first+words<=gpu.size());std::copy_n(p,words,gpu.data()+first);};
    auto stats=cache.update(source,send);check(stats.bytes==source.size()*4&&stats.ranges==1);check(gpu==source);
    stats=cache.update(source,send);check(stats.bytes==0&&stats.ranges==0);
    source.front()=0x12345678;source[1024]=0xabcdef01;source.back()=0x87654321;
    stats=cache.update(source,send);check(gpu==source);check(stats.ranges==1);check(stats.bytes==source.size()*4);
    source[1024]=0xdeadbeef;stats=cache.update(source,send);check(gpu==source);check(stats.bytes==4096&&stats.ranges==1);
    source.front()^=1;source.back()^=1;unsigned attempted=0;bool threw=false;
    try{cache.update(source,[&](auto first,auto words,const auto* p){send(first,words,p);if(++attempted==1)throw std::runtime_error("injected device submission failure");});}catch(const std::runtime_error&){threw=true;}
    check(threw);stats=cache.update(source,send);check(stats.ranges==1&&stats.bytes==source.size()*4&&gpu==source);
    cache.invalidate();std::fill(gpu.begin(),gpu.end(),0);stats=cache.update(source,send);check(gpu==source&&stats.bytes==source.size()*4);
    source.resize(777);gpu.resize(777);stats=cache.update(source,send);check(gpu==source&&stats.bytes==source.size()*4);
    std::uint64_t total=0,full=0;unsigned transitions=0;double averageMs=0;
    if(argc>1){
        EncodedUploadCache original;std::vector<std::uint32_t> target;
        for(int i=1;i<argc;++i){auto snapshot=load(argv[i]);target.resize(snapshot.size());auto r=original.update(snapshot,[&](auto a,auto n,const auto* p){std::copy_n(p,n,target.data()+a);});check(target==snapshot);total+=r.bytes;full+=snapshot.size()*4;++transitions;}
        if(argc>=3){auto a=load(argv[argc-2]),b=load(argv[argc-1]);EncodedUploadCache measured;measured.update(a,[](auto,auto,const auto*){});auto start=std::chrono::steady_clock::now();
            for(unsigned i=0;i<200;++i)measured.update(i%2?a:b,[](auto,auto,const auto*){});
            averageMs=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count()/200;
        }
    }
    std::cout<<"{\"passed\":true,\"checks\":"<<checks<<",\"original_snapshot_transitions\":"<<transitions<<",\"uploaded_bytes\":"<<total<<",\"full_upload_bytes\":"<<full<<",\"planner_and_shadow_average_ms\":"<<averageMs<<",\"byte_exact_reconstruction\":true,\"device_failure_invalidates_cache\":true,\"graphics_performance_measurement\":false,\"windows_execution\":false}\n";
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}
