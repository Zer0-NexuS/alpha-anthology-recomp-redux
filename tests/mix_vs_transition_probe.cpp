// Pad-driven MIX transition replay. Capture the actual turbo raster every field
// and observe the reported native callback without changing guest instructions.
#include "../src/scene_composition.h"
#include "../third_party/cps2recomp/runtime/native.h"
#include <sodium.h>
#include <algorithm>
#include <fstream>
#include <iostream>
#include <map>
#include <sstream>

static cps2recomp::NativeFn reportedOriginal=nullptr;
static uint64_t reportedCalls=0;
static void reported(cps2recomp::M68K &c){++reportedCalls;reportedOriginal(c);}

int main(int argc,char **argv) try {
    if(argc<5||sodium_init()<0)return 2;
    auto assets=std::make_shared<alpha::Assets>(argv[1]);
    if(!assets->mix)throw std::runtime_error("Current MIX media required");
    alpha::NativeGame game(assets);const std::filesystem::path out=argv[3];
    std::filesystem::create_directories(out);
    const unsigned fields=std::stoul(argv[4]);
    if(argc>5&&std::string_view(argv[5])!="-"){
        std::ifstream input(argv[5],std::ios::binary);
        std::vector<uint8_t> state((std::istreambuf_iterator<char>(input)),{});
        if(!input)throw std::runtime_error("Missing initial state");game.load(state);
    }
    auto &m=game.machine();
    const auto *production=m.cpu.nativeCode;
    auto observed=*production;
    std::vector<cps2recomp::NativeEntry> entries(production->entries,production->entries+production->entryCount);
    const auto found=std::lower_bound(entries.begin(),entries.end(),0x41e86u,[](const auto &a,uint32_t p){return a.address<p;});
    if(found==entries.end()||found->address!=0x41e86||!found->fn)
        throw std::runtime_error("Reported callback 041E86 is absent");
    reportedOriginal=found->fn;found->fn=reported;observed.entries=entries.data();m.cpu.nativeCode=&observed;
    std::cout<<"MIX_VS_REGISTRY entries="<<production->entryCount<<" reported_041E86=present\n";
    std::map<unsigned,rhk::net::Pads> inputs;std::ifstream script(argv[2]);
    if(!script)throw std::runtime_error("Missing input route");
    for(std::string line;std::getline(script,line);){std::istringstream row(line);unsigned frame,p1,p2;
        if(row>>frame>>std::hex>>p1>>p2)inputs[frame]={p1,p2};}
    std::ofstream trace(out/"fields.csv");trace<<"field,main,sub,part,phase,p1_character,p2_character,p1_cursor,p2_cursor,reported_calls\n";
    auto capture=[&](unsigned field){
        const auto pixels=alpha::ReadMixFrame(game);
        std::ofstream shot(out/(std::to_string(field)+".ppm"),std::ios::binary);
        shot<<"P6\n"<<cps2recomp::Video::kTurboWidth<<' '<<cps2recomp::Video::kTurboHeight<<"\n255\n";
        for(auto v:pixels){const char rgb[]{char(v),char(v>>8),char(v>>16)};shot.write(rgb,3);}
        if(!shot)throw std::runtime_error("Transition capture failed");
        std::ofstream ram(out/(std::to_string(field)+".ram"),std::ios::binary);ram.write(reinterpret_cast<const char*>(m.cpu.ram),65536);
    };
    rhk::net::Pads pads{};unsigned battle=0,versus=0;
    std::array<unsigned,4> previous{};
    for(unsigned field=0;field<fields;++field){
        if(auto it=inputs.find(field);it!=inputs.end())pads=it->second;
        m.drawing=true;game.step(pads);
        const auto pixels=alpha::ReadMixFrame(game); // exercise every raster, including VS wipes
        if(pixels.size()!=cps2recomp::Video::kTurboWidth*cps2recomp::Video::kTurboHeight)
            throw std::runtime_error("MIX raster dimensions differ");
        const std::array<unsigned,4> state{m.Read16(0xff8000),m.Read16(0xff8004),m.Read16(0xff8008),m.Read16(0xff800c)};
        if(state[0]==2&&state[1]==4&&state[2]==4)++versus;
        if(state[0]==2&&state[1]==4&&state[2]==6&&state[3]==6)++battle;
        trace<<field;for(auto v:state)trace<<','<<v;
        trace<<','<<unsigned(m.Read8(0xff8502))<<','<<unsigned(m.Read8(0xff8902))
             <<','<<unsigned(m.Read8(0xff8532))<<','<<unsigned(m.Read8(0xff8932))<<','<<reportedCalls<<'\n';
        if(field==1315||field==1500||field==1800||field==2000||field==2300||field==2600||field==2934||field==fields-1||state!=previous)capture(field);
        if(field==1500){
            auto stateBytes=game.save();std::ofstream save(out/"selector.state",std::ios::binary);
            save.write(reinterpret_cast<const char*>(stateBytes.data()),stateBytes.size());
        }
        previous=state;
    }
    m.cpu.nativeCode=production;
    if(m.cpu.interpreted||m.soundCpu.interpreted)throw std::runtime_error("Interpreter fallback used");
    std::cout<<"MIX_VS_PROBE_PASS fields="<<fields<<" versus="<<versus<<" battle="<<battle
             <<" reported_041E86_calls="<<reportedCalls<<" interpreted=0/0\n";
    if(argc>6&&std::string_view(argv[6])=="--require-reported"&&(!reportedCalls||!battle))return 3;
    return 0;
}catch(const std::exception &e){std::cerr<<e.what()<<'\n';return 1;}
