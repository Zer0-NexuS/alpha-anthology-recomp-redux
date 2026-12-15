// Developer-only native CPU/packet throughput measurement. Graphics disabled;
// zero framebuffer feedback is an explicit profiling boundary, never a player fallback.
#include "session.h"
#include <sodium.h>
#include <atomic>
#include <chrono>
#include <csignal>
#include <cstring>
#include <fstream>
#include <iostream>
#include <sstream>
#include <thread>
#include <time.h>
#include <ucontext.h>
#include <unistd.h>
static std::uintptr_t samples[1<<20];static volatile sig_atomic_t used=0;
static void sample(int,siginfo_t*,void* p){if(used<int(std::size(samples)))samples[used++]=static_cast<ucontext_t*>(p)->uc_mcontext.gregs[REG_RIP];}
static std::uint64_t cpu(){timespec t;clock_gettime(CLOCK_THREAD_CPUTIME_ID,&t);return std::uint64_t(t.tv_sec)*1000000000ull+t.tv_nsec;}
int main(int argc,char**argv)try{
 if(argc!=6||std::string(argv[1])!="--headless-profile")throw std::runtime_error("Private usage: --headless-profile game input-script work fields");
 auto image=alpha::naomi::load_game(argv[2]);std::filesystem::path out=argv[4];std::filesystem::create_directories(out);auto limit=std::stoull(argv[5]);{std::ifstream maps("/proc/self/maps");std::ofstream dump(out/"process-maps.txt");dump<<maps.rdbuf();}
 struct Input{std::uint64_t frame;std::uint32_t player[2];};std::vector<Input> events;std::ifstream f(argv[3]);std::string line;while(std::getline(f,line)){if(auto p=line.find('#');p!=std::string::npos)line.resize(p);std::istringstream s(line);s>>std::ws;if(s.eof())continue;Input v{};if(!(s>>v.frame>>std::hex>>v.player[0]>>v.player[1]))throw std::runtime_error("Invalid input script");events.push_back(v);}
 std::uint64_t frames=0,renders=0,audio=0,left=0,right=0,upload=0;std::uint32_t pads[2]{};std::ostringstream ramHashes,packetHashes;unsigned ramCheckpoints=0,packetCheckpoints=0;std::size_t e=0;crypto_hash_sha256_state hash;crypto_hash_sha256_init(&hash);
 struct sigaction a{};a.sa_sigaction=sample;a.sa_flags=SA_SIGINFO;sigemptyset(&a.sa_mask);sigaction(SIGRTMIN,&a,nullptr);sigevent event{};event.sigev_notify=SIGEV_THREAD_ID;event.sigev_signo=SIGRTMIN;event._sigev_un._tid=gettid();timer_t timer; if(timer_create(CLOCK_THREAD_CPUTIME_ID,&event,&timer))throw std::runtime_error("Cannot sample native worker CPU");itimerspec time{};time.it_value.tv_nsec=time.it_interval.tv_nsec=1000000;timer_settime(timer,0,&time,nullptr);
 alpha::naomi::HostCallbacks host;host.inspect=[&](auto field,auto ram){if(field==600||field==1800||field==3000||field==6000){unsigned char d[32];char h[65];crypto_hash_sha256(d,ram.data(),ram.size());sodium_bin2hex(h,sizeof(h),d,sizeof(d));if(ramCheckpoints++)ramHashes<<',';ramHashes<<"\""<<field<<"\":\""<<h<<"\"";}};host.native_dispatch=std::getenv("ALPHA_TEST_LEGACY_DISPATCH")==nullptr;host.stopping=[&]{return frames>=limit;};host.vblank=[&](auto frame){frames=frame;while(e<events.size()&&events[e].frame<=frame){std::copy_n(events[e].player,2,pads);++e;}};host.input=[&](unsigned p){return pads[p];};host.audio=[&](auto data){audio+=data.size()/2;for(unsigned i=0;i<data.size();i+=2){left+=data[i]!=0;right+=data[i+1]!=0;}crypto_hash_sha256_update(&hash,reinterpret_cast<const unsigned char*>(data.data()),data.size_bytes());};host.render=[&](auto packet){++renders;upload+=packet.videoBytes();if(renders==1800||renders==2100||renders==2700||renders==3300||renders==3500){crypto_hash_sha256_state h;crypto_hash_sha256_init(&h);for(auto pair:{std::pair<const void*,std::size_t>{packet.videoData(),packet.videoBytes()},{packet.commands.data(),packet.commands.size()*sizeof(alpha::naomi::DrawCommand)},{packet.tiles.data(),packet.tiles.size()*4},{packet.registers.data(),packet.registers.size()*4}})crypto_hash_sha256_update(&h,static_cast<const unsigned char*>(pair.first),pair.second);unsigned char d[32];char hex[65];crypto_hash_sha256_final(&h,d);sodium_bin2hex(hex,sizeof(hex),d,sizeof(d));if(packetCheckpoints++)packetHashes<<',';packetHashes<<"\""<<renders<<"\":\""<<hex<<"\"";}if(std::getenv("ALPHA_PROFILE_CAPTURE")&&(renders==1800||renders==2100||renders==2700||renders==3300||renders==3500)){std::ofstream v(out/("vram-"+std::to_string(renders)+".bin"),std::ios::binary);v.write(static_cast<const char*>(packet.videoData()),packet.videoBytes());}unsigned fmt=unsigned(packet.destination.format),bpp=fmt==2?3:fmt==3?4:2;return std::vector<std::uint32_t>((packet.width*packet.height*bpp+3)/4);};
 auto start=std::chrono::steady_clock::now();auto startCpu=cpu();alpha::naomi::run_game(image,out/"profile-only.save",host);auto cpuNs=cpu()-startCpu;auto wallNs=std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now()-start).count();timer_delete(timer);std::ofstream pcs(out/"cpu-pcs.bin",std::ios::binary);pcs.write(reinterpret_cast<const char*>(samples),used*sizeof(*samples));unsigned char digest[32];crypto_hash_sha256_final(&hash,digest);char hex[65];sodium_bin2hex(hex,sizeof(hex),digest,sizeof(digest));
 std::cout<<"{\"graphics_disabled\":true,\"playback_acceptance\":false,\"fields\":"<<frames<<",\"renders\":"<<renders<<",\"wall_seconds\":"<<double(wallNs)/1e9<<",\"ordered_cpu_seconds\":"<<double(cpuNs)/1e9<<",\"max_native_fields_per_second\":"<<double(frames)*1e9/wallNs<<",\"sampled_cpu_pcs\":"<<used<<",\"ram_checkpoints\":{"<<ramHashes.str()<<"},\"packet_checkpoints\":{"<<packetHashes.str()<<"},\"audio_frames\":"<<audio<<",\"left_nonzero\":"<<left<<",\"right_nonzero\":"<<right<<",\"audio_sha256\":\""<<hex<<"\",\"vram_packet_bytes\":"<<upload<<"}\n";
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}
