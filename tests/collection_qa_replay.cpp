// Reproduce ordinary controller routes; record actual raster and audio output.
#include "../src/scene_composition.h"
#include <sodium.h>
#include <algorithm>
#include <fstream>
#include <iostream>
#include <map>
#include <sstream>

int main(int argc,char **argv) try {
    if(argc!=7||sodium_init()<0)return 2;
    auto assets=std::make_shared<alpha::Assets>(argv[1]);
    alpha::NativeGame game(assets);const bool wide=std::string_view(argv[5])=="wide";
    game.wideGameplay(wide);alpha::WideScene scene;auto &m=game.machine();
    const std::filesystem::path out=argv[3];std::filesystem::create_directories(out);
    const unsigned frames=std::stoul(argv[4]),interval=std::stoul(argv[6]);
    std::map<unsigned,rhk::net::Pads> inputs;std::ifstream script(argv[2]);
    if(!script)throw std::runtime_error("Missing controller route");
    for(std::string line;std::getline(script,line);){std::istringstream row(line);unsigned f,p1,p2;
        if(row>>f>>std::hex>>p1>>p2)inputs[f]={p1,p2};}
    std::ofstream trace(out/"fields.csv"),audio(out/"audio.s16",std::ios::binary),commands(out/"commands.csv");
    trace<<"field,main,sub,part,phase,stage,camera,p1id,p2id,p1life,p2life,p1com,p2com,stagerows,peak,energy,sample_start,samples\n";
    commands<<"field,pc,main,sub,part,command,requested,delivered,target,param\n";
    unsigned field=0;uint64_t samples=0;auto original=m.resourceWrite;
    m.resourceWrite=[&](uint32_t at,uint16_t value,uint16_t mask){
        const bool request=at==0x61801e&&(mask&0xff)&&(value&0xff)!=0xff;
        const unsigned cmd=(m.soundRam[0]<<8)|m.soundRam[1],target=m.soundRam[2],param=(m.soundRam[3]<<8)|m.soundRam[4];
        const bool handled=original&&original(at,value,mask);
        if(request)commands<<field<<','<<std::hex<<m.cpu.pc<<','<<m.Read16(0xff8000)<<','<<m.Read16(0xff8004)<<','<<m.Read16(0xff8008)
            <<','<<cmd<<','<<value<<','<<((m.soundRam[0]<<8)|m.soundRam[1])<<','<<target<<','<<param<<std::dec<<'\n';
        return handled;
    };
    rhk::net::Pads pads{};std::array<unsigned,4> before{};
    for(;field<frames;++field){
        if(auto it=inputs.find(field);it!=inputs.end())pads=it->second;
        const auto output=scene.step(game,pads);unsigned peak=0;uint64_t energy=0;
        for(auto sample:output.audio){peak=std::max(peak,unsigned(std::abs(int(sample))));energy+=int64_t(sample)*sample;}
        const std::array<unsigned,4> state{m.Read16(0xff8000),m.Read16(0xff8004),m.Read16(0xff8008),m.Read16(0xff800c)};
        trace<<field;for(auto value:state)trace<<','<<value;
        trace<<','<<m.Read16(0xff8100)/2<<','<<m.Read16(0xff82a2)<<','<<unsigned(m.Read8(0xff8517))<<','<<unsigned(m.Read8(0xff8917))
            <<','<<m.Read16(0xff8454)<<','<<m.Read16(0xff8854)<<','<<unsigned(m.Read8(0xff4311))<<','<<unsigned(m.Read8(0xff4310))
            <<','<<scene.stageLines()<<','<<peak<<','<<energy<<','<<samples<<','<<output.audio.size()/2<<'\n';
        audio.write(reinterpret_cast<const char*>(output.audio.data()),output.audio.size()*2);samples+=output.audio.size()/2;
        if(interval&&(field%interval==0||state!=before)){
            const auto pixels=wide?scene.picture().pixels:alpha::ReadAuthenticFrame(game);const unsigned width=wide?512:384;
            const auto name=std::to_string(field)+"_"+std::to_string(state[0])+"-"+std::to_string(state[1])+"-"+std::to_string(state[2])+".ppm";
            std::ofstream shot(out/name,std::ios::binary);shot<<"P6\n"<<width<<" 224\n255\n";
            for(auto p:pixels){const char rgb[]{char(p),char(p>>8),char(p>>16)};shot.write(rgb,3);}
            if(!shot)throw std::runtime_error("Screenshot write failed");
        }
        before=state;
    }
    m.resourceWrite=original;
    if(m.cpu.interpreted||m.soundCpu.interpreted)throw std::runtime_error("Interpreted instructions in native replay");
    std::cout<<assets->key()<<" fields="<<field<<" samples="<<samples<<" interpreted=0/0\n";
}catch(const std::exception &e){std::cerr<<e.what()<<'\n';return 1;}
