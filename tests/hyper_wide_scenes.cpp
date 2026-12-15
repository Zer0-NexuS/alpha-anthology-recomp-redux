#include "../src/scene_composition.h"
#include "../src/state_with_frame.h"
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <set>
#include <sstream>

namespace {
thread_local bool wingObject=false;
bool markWing(uint32_t,uint16_t){return wingObject;}
int wing(unsigned palette){
    if(palette<4||palette==12||palette==27)return -1;
    if((palette>=4&&palette<8)||palette==13||palette==28)return 1;
    return 0;
}
uint64_t verifyVsTranslation(alpha::NativeGame &game,const alpha::SceneFrame &wide){
    auto &v=game.machine().video;const auto before=game.save();
    const auto place=v.placeObject;const auto predicate=v.panelObject;
    const bool marks=v.markObjects;uint64_t count[2]={};
    v.markObjects=true;v.panelObject=markWing;v.placeObjectKeepsY=true;
    v.placeObject=[](uint32_t,uint16_t attr,int&,int&){wingObject=wing(attr&31)!=0;return true;};
    std::array<uint32_t,384> source;
    for(unsigned y=0;y<224;++y){
        v.RenderLine(y,source.data());
        for(unsigned x=0;x<384;++x)if(source[x]&0x40000000){
            const int side=wing((source[x]>>24)&31),dest=int(x)+64+side*64;
            if(!side||dest<0||dest>=512)throw std::runtime_error("Invalid marked VS wing");
            if((source[x]&0xffffff)!=(wide.pixels[y*512+dest]&0xffffff))
                throw std::runtime_error("VS native pixel changed after translation at x="+std::to_string(x)+" y="+std::to_string(y));
            ++count[side>0];
        }
    }
    v.placeObject=place;v.panelObject=predicate;v.markObjects=marks;v.placeObjectKeepsY=false;
    if(game.save()!=before||!count[0]||!count[1])throw std::runtime_error("VS probe changed state or missed a player");
    return count[0]+count[1];
}
}

void capture(const std::filesystem::path &path,const alpha::SceneFrame &f){
    std::ofstream out(path,std::ios::binary);out<<"P6\n"<<f.width<<" "<<f.height<<"\n255\n";
    for(auto c:f.pixels){const char rgb[]={char(c),char(c>>8),char(c>>16)};out.write(rgb,3);}
    if(!out)throw std::runtime_error("Cannot write actual scene capture");
}

int main(int argc,char **argv)try{
    if(argc!=5)return 2;
    const auto assets=std::make_shared<alpha::Assets>(argv[1]);
    if(!assets->hyper)throw std::runtime_error("HYPER assets required");
    alpha::NativeGame narrow(assets),wide(assets);alpha::WideScene scene;
    std::map<unsigned,rhk::net::Pads> inputs;std::ifstream script(argv[2]);std::string line;
    while(std::getline(script,line)){
        if(line.empty()||line[0]=='#')continue;
        std::istringstream row(line);unsigned n;uint64_t a,b;
        if(row>>n>>std::hex>>a>>b)inputs[n]={a,b};
    }
    const std::filesystem::path output=argv[3];std::filesystem::create_directories(output);
    const unsigned frames=std::stoul(argv[4]);
    std::set<std::array<unsigned,3>> states;
    rhk::net::Pads pads{};unsigned menuFrames=0,battleFrames=0;uint64_t bannerPixels=0,vsPixels=0;
    for(unsigned tick=0;tick<frames;++tick){
        if(auto i=inputs.find(tick);i!=inputs.end())pads=i->second;
        const auto a=narrow.step(pads),b=scene.step(wide,pads);
        if(narrow.save()!=wide.save()||a.audio!=b.audio)
            throw std::runtime_error("Presentation changed game/audio at tick "+std::to_string(tick));
        auto &m=wide.machine();
        if(scene.stageLines()+scene.menuLines()!=224)throw std::runtime_error("Raster rows were padded or omitted");
        if(scene.menuLines()){
            ++menuFrames;
            for(unsigned y=0;y<224;++y)if(scene.menuRow(y))for(unsigned x=0;x<384;++x){
                // VS wing objects intentionally move; retain an independent
                // exact center check on its untouched central 64 columns.
                if(scene.shiftedMenuRow(y)&&(x<160||x>=224))continue;
                if((scene.picture().pixels[y*512+x+64]&0xffffff)!=(narrow.machine().Picture()[y*384+x]&0xffffff))
                    throw std::runtime_error("Non-battle original center differs at tick "+std::to_string(tick)+
                        " x="+std::to_string(x)+" y="+std::to_string(y)+" menu_rows="+std::to_string(scene.menuLines())+
                        " battle_rows="+std::to_string(scene.stageLines()));
            }
        }else ++battleFrames;
        if(m.pictureLine||m.video.placeObject||m.video.tileOverride||m.video.wide.side)
            throw std::runtime_error("Presentation observer leaked into simulation");
        const std::array<unsigned,3> state{m.Read16(0xff8000),m.Read16(0xff8004),m.Read16(0xff8008)};
        if(tick==768&&state==std::array<unsigned,3>{2,4,4})vsPixels+=verifyVsTranslation(narrow,scene.picture());
        // Fixed ordinary-input checkpoints after both animated strips have
        // entered. During entry/exit the strip does not cover all 16 rows;
        // newly exposed portrait animation there must retain its own pixels.
        if((tick==360||tick==480||tick==600)&&state==std::array<unsigned,3>{2,2,4}){
            for(unsigned y=0;y<224;++y)if(scene.menuRow(y)&&(y<16||y>=208))
                for(unsigned x=0;x<512;++x)if(x<64||x>=448){
                    const unsigned original=x<64?x+256:x-384;
                    if((scene.picture().pixels[y*512+x]&0xffffff)!=(narrow.machine().Picture()[y*384+original]&0xffffff)){
                        const std::vector<uint32_t> source(narrow.machine().Picture(),narrow.machine().Picture()+384*224);
                        const auto file=alpha::EncodeStateWithFrame(wide.save(),source,scene.picture().pixels);
                        std::ofstream saved(output/"failure.state",std::ios::binary);saved.write(reinterpret_cast<const char*>(file.data()),file.size());
                        capture(output/"failure.ppm",scene.picture());
                        throw std::runtime_error("Native banner continuation differs at tick "+std::to_string(tick)+
                            " x="+std::to_string(x)+" y="+std::to_string(y)+
                            " actual="+std::to_string(scene.picture().pixels[y*512+x]&0xffffff)+
                            " source="+std::to_string(narrow.machine().Picture()[y*384+original]&0xffffff));
                    }
                    ++bannerPixels;
                }
        }
        if(states.insert(state).second||tick%120==0){
            const std::string name=std::to_string(tick)+"_"+std::to_string(state[0])+"_"+std::to_string(state[1])+"_"+std::to_string(state[2])+".ppm";
            capture(output/name,scene.picture());
            std::cout<<"capture "<<name<<" menu_rows="<<scene.menuLines()<<" battle_rows="<<scene.stageLines()<<std::endl;
        }
        if(state==std::array<unsigned,3>{2,4,4}&&tick%24==0){
            const auto stem=std::to_string(tick)+"_vs_"+std::to_string(m.Read16(0xff800c));
            capture(output/(stem+".ppm"),scene.picture());
            const std::vector<uint32_t> source(narrow.machine().Picture(),narrow.machine().Picture()+384*224);
            const auto file=alpha::EncodeStateWithFrame(wide.save(),source,scene.picture().pixels);
            std::ofstream saved(output/(stem+".state"),std::ios::binary);
            saved.write(reinterpret_cast<const char*>(file.data()),file.size());
            std::cout<<"VS capture "<<stem<<" counter="<<m.Read16(0xff8080)<<std::endl;
        }
    }
    if(wide.machine().cpu.interpreted||wide.machine().soundCpu.interpreted)throw std::runtime_error("CPU interpreter used");
    std::cout<<"HYPER scene check: frames="<<frames<<" native_menu_frames="<<menuFrames<<" native_battle_frames="<<battleFrames
             <<" distinct_states="<<states.size()<<" banner_pixels="<<bannerPixels
             <<" translated_vs_pixels="<<vsPixels
             <<" state_audio_equal=1 unchanged_nonbattle_center_equal=1 interpreted=0/0\n";
    return 0;
}catch(const std::exception &e){std::cerr<<e.what()<<'\n';return 1;}
