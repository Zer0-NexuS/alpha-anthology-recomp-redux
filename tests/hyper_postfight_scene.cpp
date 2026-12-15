// Ordinary-input full-width arena trace; freeze the first actual post-fight
// state for short, repeatable renderer/camera comparisons.
#include "../src/scene_composition.h"
#include "../src/state_with_frame.h"
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <sstream>

void picture(const std::filesystem::path &path,const alpha::SceneFrame &f){
    std::ofstream out(path,std::ios::binary);out<<"P6\n"<<f.width<<" "<<f.height<<"\n255\n";
    for(auto c:f.pixels){const char p[]={char(c),char(c>>8),char(c>>16)};out.write(p,3);}
    if(!out)throw std::runtime_error("Cannot save actual post-fight picture");
}
int main(int argc,char **argv)try{
    if(argc!=5)return 2;
    auto assets=std::make_shared<alpha::Assets>(argv[1]);
    if(!assets->hyper)throw std::runtime_error("HYPER input required");
    alpha::NativeGame game(assets);game.wideGameplay(true);alpha::WideScene scene;
    const std::filesystem::path output=argv[3];std::filesystem::create_directories(output);
    std::ifstream script(argv[2]);std::map<unsigned,rhk::net::Pads> inputs;std::string line;
    while(std::getline(script,line)){
        if(line.empty()||line[0]=='#')continue;
        std::istringstream in(line);unsigned tick;uint64_t a,b;
        if(in>>tick>>std::hex>>a>>b)inputs[tick]={a,b};
    }
    rhk::net::Pads pads{};alpha::SceneFrame previous;unsigned postFrames=0,first=0;
    std::array<unsigned,4> old{};
    for(unsigned tick=0;tick<std::stoul(argv[4]);++tick){
        if(auto p=inputs.find(tick);p!=inputs.end())pads=p->second;
        scene.step(game,pads);auto &m=game.machine();
        const std::array<unsigned,4> phase{m.Read16(0xff8000),m.Read16(0xff8004),m.Read16(0xff8008),m.Read16(0xff800c)};
        const bool post=phase[0]==2&&phase[1]==4&&phase[2]==8;
        if(phase!=old||post){
            std::cout<<"tick="<<tick<<" phase="<<phase[0]<<','<<phase[1]<<','<<phase[2]<<','<<phase[3]
                <<" stage="<<m.Read16(0xff8100)/2<<" camera="<<m.Read16(0xff82a2)
                <<" ends="<<m.Read16(0xff82c4)<<','<<m.Read16(0xff82c6)
                <<" stage_rows="<<scene.stageLines()<<" menu_rows="<<scene.menuLines()<<std::endl;
        }
        old=phase;
        if(post){
            ++postFrames;
            if(postFrames==1){
                first=tick;
                picture(output/"last_combat.ppm",previous);
                const std::vector<uint32_t> source(m.Picture(),m.Picture()+384*224);
                const auto data=alpha::EncodeStateWithFrame(game.save(),source,scene.picture().pixels);
                std::ofstream f(output/"postfight.state",std::ios::binary);
                f.write(reinterpret_cast<const char*>(data.data()),data.size());
                if(!f)throw std::runtime_error("Cannot freeze actual post-fight state");
            }
            if(postFrames==1||postFrames==12)picture(output/("post_"+std::to_string(postFrames)+".ppm"),scene.picture());
        }
        if(postFrames&&tick>first+60){picture(output/"after_postfight.ppm",scene.picture());break;}
        previous=scene.picture();
    }
    if(!postFrames)throw std::runtime_error("Ordinary-input trace did not reach match end");
    if(game.machine().cpu.interpreted||game.machine().soundCpu.interpreted)throw std::runtime_error("Interpreter used");
    std::cout<<"HYPER full-width post-fight trace: post_frames="<<postFrames<<" first="<<first<<" interpreted=0/0\n";
    return 0;
}catch(const std::exception &e){std::cerr<<e.what()<<'\n';return 1;}
