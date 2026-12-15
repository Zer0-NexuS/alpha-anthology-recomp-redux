// Private CPU memory-handoff measurement using original native-game snapshots.
// This measures copies/planning only; it does not measure GPU work or player FPS.
#include "../src/gpu/prepared_encoded_upload.h"
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <numeric>
#include <stdexcept>
using namespace alpha::gpu;
int main(int argc,char**argv)try{
    if(argc!=2)throw std::runtime_error("usage: snapshot-directory");
    std::vector<std::vector<std::uint8_t>> scenes;
    for(unsigned field:{1800,2100,2700,3300,3500}){
        auto path=std::filesystem::path(argv[1])/("vram-"+std::to_string(field)+".bin");
        std::ifstream f(path,std::ios::binary|std::ios::ate);if(!f||f.tellg()!=16777216)throw std::runtime_error("Missing original VRAM snapshot");
        scenes.emplace_back(std::size_t(f.tellg()));f.seekg(0);f.read(reinterpret_cast<char*>(scenes.back().data()),scenes.back().size());if(!f)throw std::runtime_error("Snapshot read failed");
    }
    std::vector<double> before,after;std::uint64_t baselineBytes=0,preparedBytes=0;
    for(unsigned round=0;round<7;++round){
        auto measure=[&](bool prepared){
            EncodedUploadCache old;EncodedResourcePlanner planner;PreparedUploadState consumer;
            std::vector<std::uint8_t> retained(16777216);std::uint64_t uploaded=0;
            auto upload=[&](unsigned first,unsigned words,const void* data){std::memcpy(retained.data()+first*4,data,words*4);};
            auto start=std::chrono::steady_clock::now();
            for(unsigned field=0;field<100;++field){
                const auto& source=scenes[field/20];
                if(prepared){auto plan=planner.prepare(source);uploaded+=consumer.update(plan,upload).bytes;}
                else{std::vector<std::uint32_t> snapshot(source.size()/4);std::memcpy(snapshot.data(),source.data(),source.size());uploaded+=old.update(snapshot,upload).bytes;}
            }
            auto ns=std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now()-start).count();
            if(retained!=scenes.back())throw std::runtime_error("Memory handoff changed encoded bytes");
            if(prepared){preparedBytes=uploaded;after.push_back(double(ns)/100/1e6);}else{baselineBytes=uploaded;before.push_back(double(ns)/100/1e6);}
        };
        // Alternate order so warm-cache / host load effects do not always favor
        // the same implementation. Both paths receive the same original bytes.
        measure(round%2);measure(!(round%2));
    }
    if(baselineBytes!=preparedBytes)throw std::runtime_error("Upload byte counts differ");
    std::sort(before.begin(),before.end());std::sort(after.begin(),after.end());
    std::cout<<"{\"passed\":true,\"private_cpu_test\":true,\"original_vram_snapshots\":5,\"rounds\":7,\"frames_per_round\":100,\"snapshot_and_window_scan_ms_median\":"<<before[3]<<",\"prepared_lease_ms_median\":"<<after[3]<<",\"uploaded_bytes_per_round\":"<<preparedBytes<<",\"full_snapshot_bytes_per_round_before\":1677721600,\"full_snapshot_bytes_per_round_after\":0,\"initial_shadow_bytes\":16777216,\"encoded_bytes_equal\":true,\"windows_gpu_execution\":false,\"fps_acceptance\":false}\n";
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
