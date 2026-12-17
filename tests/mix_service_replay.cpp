// Execute the same cold reset/test-switch path as the collection service entry.
#include "../src/scene_composition.h"
#include "../third_party/cps2recomp/runtime/native.h"
#include <sodium.h>
#include <algorithm>
#include <fstream>
#include <iostream>
#include <map>
#include <sstream>

static std::map<uint32_t,cps2recomp::NativeFn> serviceOriginalHandlers;
static std::map<uint32_t,uint64_t> serviceHandlerCalls;
static void observeServiceHandler(cps2recomp::M68K &cpu){
    const auto pc=cpu.pc;++serviceHandlerCalls[pc];serviceOriginalHandlers.at(pc)(cpu);
}

int main(int argc,char **argv) try {
    if(argc!=5||sodium_init()<0)return 2;
    auto assets=std::make_shared<alpha::Assets>(argv[1]);
    if(!assets->mix)throw std::runtime_error("Current MIX media required");
    alpha::NativeGame game(assets);auto &m=game.machine();
    const auto *production=m.cpu.nativeCode;auto observed=*production;
    std::vector<cps2recomp::NativeEntry> entries(production->entries,production->entries+production->entryCount);
    for(uint32_t pc:{0xff18u,0x104ccu,0x10528u,0x10594u,0x105e2u,0x1066eu,0x10738u,0x10790u,0x10818u,0x10846u,0x108d2u,0xfefeu,0x1410u,0x142cu,0x1440u}){
        auto it=std::lower_bound(entries.begin(),entries.end(),pc,[](const auto &entry,uint32_t value){return entry.address<value;});
        if(it==entries.end()||it->address!=pc||!it->fn)throw std::runtime_error("Original service or exception handler is absent");
        serviceOriginalHandlers[pc]=it->fn;it->fn=observeServiceHandler;
    }
    observed.entries=entries.data();m.cpu.nativeCode=&observed;
    const std::filesystem::path out=argv[2];std::filesystem::create_directories(out);
    std::map<unsigned,rhk::net::Pads> events;std::ifstream script(argv[3]);
    for(std::string line;std::getline(script,line);){std::istringstream row(line);unsigned f,a,b;
        if(row>>f>>std::hex>>a>>b)events[f]={a,b};}
    std::ofstream trace(out/"fields.csv");trace<<"field,main,sub,part,phase,90,92,94,96,98,calls_0104CC,calls_010790,calls_001440\n";
    rhk::net::Pads pads{};
    for(unsigned f=0,n=std::stoul(argv[4]);f<n;++f){
        const bool event=events.contains(f);if(event)pads=events.at(f);
        m.testSwitch=f<80;m.drawing=true;game.step(pads);
        auto pixels=alpha::ReadMixFrame(game);
        trace<<f;for(unsigned at:{0xff8000,0xff8004,0xff8008,0xff800c,0xff8090,0xff8092,0xff8094,0xff8096,0xff8098})trace<<','<<m.Read16(at);
        for(uint32_t pc:{0x104ccu,0x10790u,0x1440u})trace<<','<<serviceHandlerCalls[pc];trace<<std::endl;
        if(f%120==0||event||f==n-1){
            std::ofstream image(out/(std::to_string(f)+".ppm"),std::ios::binary);
            image<<"P6\n416 234\n255\n";
            for(auto p:pixels){const char rgb[]{char(p),char(p>>8),char(p>>16)};image.write(rgb,3);}
            auto bytes=game.save();std::ofstream state(out/(std::to_string(f)+".state"),std::ios::binary);state.write(reinterpret_cast<const char*>(bytes.data()),bytes.size());
        }
    }
    if(m.cpu.interpreted||m.soundCpu.interpreted)throw std::runtime_error("Interpreter fallback used");
    m.cpu.nativeCode=production;
    for(auto [pc,count]:serviceHandlerCalls)if(count)std::cout<<"MIX_SERVICE_HANDLER "<<std::hex<<pc<<std::dec<<" calls="<<count<<'\n';
    std::cout<<"MIX_SERVICE_REPLAY_PASS fields="<<argv[4]<<" interpreted=0/0\n";
    return 0;
}catch(const std::exception &e){std::cerr<<e.what()<<'\n';return 1;}
