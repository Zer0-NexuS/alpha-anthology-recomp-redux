// Diagnostic: distinguish actual menu fields from the recovered C dispatcher.
#include "../src/native_game.h"
#include "../src/scene_composition.h"
#include <fstream>
#include <iostream>
#include <sstream>
#include <set>

int main(int argc,char **argv)try{
    if(argc<3||argc>4)return 2;auto assets=std::make_shared<alpha::Assets>(argv[1]);alpha::NativeGame initial(assets);initial.machine().drawing=false;
    std::map<unsigned,rhk::net::Pads> inputs;std::ifstream script(argv[2]);std::string line;
    while(std::getline(script,line)){if(line.empty()||line[0]=='#')continue;std::istringstream row(line);unsigned n;uint64_t a,b;if(row>>n>>std::hex>>a>>b)inputs[n]={a,b};}
    rhk::net::Pads pads;for(unsigned n=0;n<2100;++n){if(auto i=inputs.find(n);i!=inputs.end())pads=i->second;initial.step(pads);}
    auto base=initial.save();
    struct Choice{const char *name;unsigned address,value;};
    for(auto choice:{Choice{"baseline",0,0},Choice{"menu_stand",0xFF4124,1},Choice{"menu_crouch",0xFF4124,2},Choice{"menu_jump",0xFF4124,3},Choice{"dispatch_crouch",0xFF4125,2},Choice{"menu_com",0xFF4124,4},Choice{"dispatch_com",0xFF4125,4}}){
        alpha::NativeGame game(assets);game.load(base);game.machine().drawing=false;if(choice.address)game.machine().Write8(choice.address,choice.value);
        std::set<uint16_t> controls;std::set<unsigned> modes;rhk::net::Bytes pose;
        for(unsigned n=0;n<120;++n){game.step({});controls.insert(game.machine().Read16(0xFF891A));modes.insert(game.machine().Read8(0xFF8924));if(n==19)pose=game.save();}
        auto &m=game.machine();std::cout<<choice.name<<" action="<<unsigned(m.Read8(0xFF4124))<<" dispatcher="<<unsigned(m.Read8(0xFF4125))<<" control126="<<unsigned(m.Read8(0xFF8926))<<" input_words=";
        for(auto v:controls)std::cout<<std::hex<<v<<",";std::cout<<std::dec<<" human_com=";for(auto v:modes)std::cout<<v<<",";std::cout<<" interpreters="<<m.cpu.interpreted<<","<<m.soundCpu.interpreted<<std::endl;
        const std::string name=choice.name;const uint16_t expected=name=="menu_crouch"?4:name=="menu_jump"?8:0;
        if(controls!=std::set<uint16_t>{expected}||modes!=std::set<unsigned>{name=="menu_com"?1u:0u}||m.cpu.interpreted||m.soundCpu.interpreted)
            throw std::runtime_error("Training live action mismatch: "+name);
        if(argc==4){
            std::filesystem::create_directories(argv[3]);alpha::NativeGame shown(assets);shown.load(pose);shown.machine().drawing=true;alpha::WideScene scene;scene.step(shown,{});
            const auto &frame=scene.picture();std::ofstream out(std::filesystem::path(argv[3])/(std::string(choice.name)+".ppm"),std::ios::binary);
            out<<"P6\n"<<frame.width<<" "<<frame.height<<"\n255\n";for(auto c:frame.pixels){char rgb[]={char(c),char(c>>8),char(c>>16)};out.write(rgb,3);}
        }
    }
    std::cout<<"Training live action checks: 7/7 passed, 120 ticks per choice. Captures show tick 21 after selection.\n";
    return 0;
}catch(const std::exception &e){std::cerr<<e.what()<<"\n";return 3;}
