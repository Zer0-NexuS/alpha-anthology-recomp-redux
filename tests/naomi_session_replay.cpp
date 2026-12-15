// Run the actual four-role production session against the native HLSL kernels.
// The developer Vulkan reference device is confined to this test executable.
#include "session.h"
#include "window_queue.h"
#include "naomi_compute_device.h"
#include <atomic>
#include <algorithm>
#include <fstream>
#include <iostream>
#include <mutex>
#include <sstream>
#include <thread>
#include <sodium.h>
#include <cstdlib>
int main(int argc,char** argv)try{
    if(argc!=6)throw std::runtime_error("usage: session-replay game input-script work draw.spv encode.spv");
    const std::filesystem::path work=argv[3];std::filesystem::create_directories(work);auto image=alpha::naomi::load_game(argv[1]);alpha::naomi::test::ComputeDevice gpu(argv[4],argv[5]);
    struct Event{std::uint64_t frame;std::uint32_t players[2];};std::vector<Event> events;std::ifstream input(argv[2]);std::string line;
    while(std::getline(input,line)){if(auto p=line.find('#');p!=std::string::npos)line.resize(p);std::istringstream s(line);s>>std::ws;if(s.eof())continue;Event e{};if(!(s>>e.frame>>std::hex>>e.players[0]>>e.players[1]))throw std::runtime_error("Invalid original controller script");events.push_back(e);}
    std::atomic<bool> stop=false,done=false;std::atomic<std::uint64_t> frames=0;std::mutex mutex;std::string error;alpha::naomi::WindowQueue queue;std::uint64_t audioFrames=0,leftNonzero=0,rightNonzero=0;std::uint32_t pads[2]{};std::size_t event=0;
    crypto_hash_sha256_state audioHash;crypto_hash_sha256_init(&audioHash);std::ostringstream ramHashes;unsigned hashes=0;
    std::thread game([&]{try{alpha::naomi::HostCallbacks host;host.language=std::getenv("ALPHA_TEST_ENGLISH")?alpha::naomi::Language::English:alpha::naomi::Language::Japanese;host.native_dispatch=std::getenv("ALPHA_TEST_LEGACY_DISPATCH")==nullptr;host.vmu_cards=[] {auto p=std::getenv("ALPHA_TEST_VMU_CARD");return std::array<std::filesystem::path,2>{p?std::filesystem::path(p):std::filesystem::path{}, {}};};
    host.inspect=[&](auto field,auto ram){if(field==600||field==1800||field==3000||field==6000){unsigned char hash[32];char hex[65];crypto_hash_sha256(hash,ram.data(),ram.size());sodium_bin2hex(hex,sizeof(hex),hash,sizeof(hash));if(hashes++)ramHashes<<',';ramHashes<<"\""<<field<<"\":\""<<hex<<"\"";}};host.render=[&](auto packet){return queue.submit(std::move(packet));};host.stopping=[&]{return stop.load();};host.input=[&](unsigned p){return pads[p];};host.vblank=[&](auto f){frames=f;while(event<events.size()&&events[event].frame<=f){std::copy_n(events[event].players,2,pads);++event;}if(f>=6000)stop=true;};host.audio=[&](auto samples){crypto_hash_sha256_update(&audioHash,reinterpret_cast<const unsigned char*>(samples.data()),samples.size_bytes());audioFrames+=samples.size()/2;for(std::size_t i=0;i<samples.size();i+=2){leftNonzero+=samples[i]!=0;rightNonzero+=samples[i+1]!=0;}};alpha::naomi::run_game(image,work/"naomi-upper.save",host);}catch(const std::exception& e){std::lock_guard lock(mutex);error=e.what();}done=true;});
    std::uint64_t renders=0;std::string graphicsError;
    try{while(!done){if(auto request=queue.take()){try{auto feedback=gpu.submit(request->packet);request->result.set_value(std::move(feedback));++renders;if(renders==1800||renders==2100||renders==2700||renders==3300||renders==3500){std::ofstream f(work/("frame-"+std::to_string(renders)+".rgba"),std::ios::binary);f.write(reinterpret_cast<const char*>(gpu.pixels.data()),gpu.pixels.size()*4);}if(renders%300==0)std::cout<<"SESSION_PROGRESS renders="<<renders<<" frames="<<frames.load()<<'\n'<<std::flush;}catch(...){request->result.set_exception(std::current_exception());throw;}}else std::this_thread::yield();}}catch(const std::exception& e){graphicsError=e.what();stop=true;queue.stop();}
    game.join();if(!graphicsError.empty())throw std::runtime_error(graphicsError);if(!error.empty())throw std::runtime_error(error);if(frames<6000||renders<5000||!leftNonzero||!rightNonzero)throw std::runtime_error("Production session acceptance incomplete");
    unsigned char digest[32];char hex[65];crypto_hash_sha256_final(&audioHash,digest);sodium_bin2hex(hex,sizeof(hex),digest,sizeof(digest));
    std::cout<<"{\"audio_sha256\":\""<<hex<<"\",\"ram_checkpoints\":{"<<ramHashes.str()<<"},\"passed\":true,\"frames\":"<<frames.load()<<",\"renders\":"<<renders<<",\"audio_frames\":"<<audioFrames<<",\"left_nonzero\":"<<leftNonzero<<",\"right_nonzero\":"<<rightNonzero<<",\"bios_required\":false,\"production_session\":true,\"windows_gpu_execution\":false,\"target_hz\":60.0}\n";
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
