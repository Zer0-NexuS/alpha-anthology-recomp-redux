#include "../src/scene_composition.h"
#include <sodium.h>

#include <array>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <sstream>

namespace {
using Pads = rhk::net::Pads;
void picture(const std::filesystem::path& file, const alpha::SceneFrame& scene) {
    std::ofstream output(file, std::ios::binary);
    output << "P6\n" << scene.width << ' ' << scene.height << "\n255\n";
    for (const auto pixel : scene.pixels) {
        const char rgb[]{char(pixel), char(pixel >> 8), char(pixel >> 16)};
        output.write(rgb, 3);
    }
    if (!output) throw std::runtime_error("Could not save gameplay capture");
}
bool battle(cps2recomp::Machine& m) {
    return m.Read16(0xff8000)==2 && m.Read16(0xff8004)==4 && m.Read16(0xff8008)==6;
}
}

int main(int argc,char** argv) try {
    if (argc<5 || sodium_init()<0) return 2;
    const auto assets=std::make_shared<alpha::Assets>(argv[1]);
    const std::filesystem::path output=argv[3];
    std::filesystem::create_directories(output);
    const bool wide=std::string_view(argv[4])=="16x9";
    const bool stopBeforeEnd = argc>5 && std::string_view(argv[5])=="nonlethal";
    const int strength=argc>6?std::stoi(argv[6],nullptr,0):0x40;
    std::ifstream script(argv[2]);
    if(!script) throw std::runtime_error("Missing input script");
    std::map<unsigned,Pads> input;
    for(std::string line;std::getline(script,line);){
        std::istringstream row(line);unsigned field;Pads p{};
        if(row>>field>>std::hex>>p.p1>>p.p2) input.emplace(field,p);
    }
    alpha::NativeGame game(assets); alpha::WideScene scene; game.wideGameplay(wide);
    auto& m=game.machine();
    Pads p{};
    int superAt=-1;
    int lethal=-1;
    int consumed=-1;
    for(unsigned field=0; field<3500; ++field){
        if(input.contains(field)) p=input.at(field);
        const auto clock=unsigned(m.Read8(0xff8108));
        if (superAt<0 && battle(m)&&m.Read16(0xff800c)>=4&&clock>0&&clock<99) {
            std::cout<<"FIGHT field="<<field<<" clock="<<clock<<" mode="<<unsigned(m.Read8(0xff8533))<<","<<unsigned(m.Read8(0xff8933))
                <<" characters="<<unsigned(m.Read8(0xff8503))<<","<<unsigned(m.Read8(0xff8903))<<std::endl;
            superAt=field;
            const auto x=m.Read16(0xff8412);
            m.Write16(0xff8812,x+75);
            m.Write16(0xff851e,144);
            if(!stopBeforeEnd) m.Write16(0xff8850,1);
        }
        const int local=superAt<0?-1:int(field)-superAt;
        if(local>=0){
            constexpr std::array<uint16_t,6> qcf{4,5,1,4,5,1};
            const auto step=(unsigned(local)/3);
            p={};
            if(step<qcf.size()){
                p.p1=qcf[step];
                if(step==5) p.p1|=uint16_t(strength);
            }
            std::cout<<"FIELD_BEGIN "<<field<<" local="<<local<<" input="<<p.p1<<" hp="<<int16_t(m.Read16(0xff8850))<<std::endl;
        }
        const bool capture=(local>=0&&local<=410&&(local%4==0));
        m.drawing=capture;
        if(wide && capture){
            scene.step(game,p);
            picture(output/(std::to_string(field)+".ppm"),scene.picture());
        }else{
            game.step(p);
            if(capture){
                alpha::SceneFrame classic{384,224,alpha::ReadAuthenticFrame(game)};
                picture(output/(std::to_string(field)+".ppm"),classic);
            }
        }
        if(local>=0){
            const auto hp=int16_t(m.Read16(0xff8850));
            if(hp<=0&&lethal<0) lethal=field;
            if(consumed<0 && m.Read16(0xff851e)<144) consumed=field;
            std::cout<<"FIELD_END "<<field<<" mode="<<m.Read16(0xff8008)<<":"<<m.Read16(0xff800c)
                <<" meter="<<m.Read16(0xff851e)<<" hp="<<hp<<" x="<<m.Read16(0xff8412)<<","<<m.Read16(0xff8812)<<std::endl;
            if(local>=420)break;
        }
    }
    std::cout<<"COMPLETE super_input_field="<<superAt<<" knockout_field="<<lethal
        <<" meter_consumed_field="<<consumed<<" interpreted="<<game.machine().cpu.interpreted<<"/"<<game.machine().soundCpu.interpreted<<std::endl;
    return (superAt>=0&&consumed>=0&&(stopBeforeEnd?lethal<0:lethal>=0)&&!m.cpu.interpreted&&!m.soundCpu.interpreted)?0:1;
} catch (const std::exception& e) {std::cerr<<"FAIL "<<e.what()<<std::endl;return 1;}
