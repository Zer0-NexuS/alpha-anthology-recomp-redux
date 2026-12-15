// Private raster captures through the same collection scene path as the player.
#include "../src/scene_composition.h"
#include <algorithm>
#include <fstream>
#include <iostream>
#include <map>
#include <set>
#include <sodium.h>
#include <sstream>

namespace {
using Pixels=std::vector<uint32_t>;
void capture(const std::filesystem::path& path,const Pixels& pixels,int width) {
    std::ofstream out(path,std::ios::binary);
    out<<"P6\n"<<width<<" 224\n255\n";
    for (const auto color:pixels) {
        const char rgb[]{char(color),char(color>>8),char(color>>16)};
        out.write(rgb,3);
    }
    if (!out) throw std::runtime_error("Capture failed");
}

uint64_t hash(const Pixels& pixels) {
    uint64_t value=14695981039346656037ull;
    for (const auto color:pixels) value=(value^(color&0xffffff))*1099511628211ull;
    return value;
}

int edge(const Pixels& pixels,int width,bool right) {
    int margin=0;
    for (int i=0;i<width/4;++i) {
        int visible=0;
        for (int y=0;y<224;++y) {
            const auto color=pixels[y*width+(right?width-1-i:i)]&0xffffff;
            visible+=color!=0&&color!=0x0f0d0a;
        }
        if (visible>=8) break;
        ++margin;
    }
    return margin;
}
}

int main(int argc,char** argv) try {
    if ((argc!=7&&argc!=9)||sodium_init()<0) return 2;
    const auto assets=std::make_shared<alpha::Assets>(argv[1]);
    const std::filesystem::path folder=argv[2];
    std::filesystem::create_directories(folder);
    const unsigned fields=std::stoul(argv[3]);
    std::map<unsigned,rhk::net::Pads> events;
    if (std::string_view(argv[4])!="-") {
        std::ifstream input(argv[4]);
        if (!input) throw std::runtime_error("Input trace missing");
        for (std::string line;std::getline(input,line);) {
            std::istringstream entry(line);
            unsigned f,p1,p2;
            if (entry>>f>>std::hex>>p1>>p2) events[f]={p1,p2};
        }
    }
    const std::string_view mode=argv[5];
    const unsigned interval=std::stoul(argv[6]);
    const unsigned captureStart=argc==9?std::stoul(argv[7]):0;
    const unsigned captureEnd=argc==9?std::stoul(argv[8]):fields;
    alpha::NativeGame game(assets);
    game.wideGameplay(mode=="wide");
    auto& m=game.machine();
    alpha::WideScene scene;
    rhk::net::Pads pads{};
    std::ofstream trace(folder/"trace.tsv");
    trace<<"field\tmain\tsub\tpart\tphase\tstageRows\tmenuRows\tleft\tright\tcenter\twide\tintro\n";
    std::array<unsigned,4> previous{};
    int stateAge=0;
    Pixels narrow(384*224);
    for (unsigned f=0;f<fields;++f) {
        if (auto it=events.find(f);it!=events.end()) pads=it->second;
        if (mode=="plain") game.step(pads);
        else scene.step(game,pads);
        const auto width=m.PictureWidth();
        if (width<384) throw std::runtime_error("Unexpected native raster size");
        for (int y=0;y<224;++y) std::copy_n(m.Picture()+y*width+(width-384)/2,384,narrow.data()+y*384);
        const auto& wide=scene.picture().pixels;
        const std::array<unsigned,4> state{m.Read16(0xff8000),m.Read16(0xff8004),m.Read16(0xff8008),m.Read16(0xff800c)};
        if (f==0||state!=previous) stateAge=0;
        else ++stateAge;
        trace<<f<<'\t'<<state[0]<<'\t'<<state[1]<<'\t'<<state[2]<<'\t'<<state[3]<<'\t'
             <<scene.stageLines()<<'\t'<<scene.menuLines()<<'\t'<<edge(wide,512,false)<<'\t'<<edge(wide,512,true)
             <<'\t'<<std::hex<<hash(narrow)<<'\t'<<hash(wide)<<std::dec<<'\t'<<scene.originalIntro()<<'\n';
        const bool versus=state[0]==2&&state[1]==4&&state[2]==(assets->alpha1||assets->alpha2Family()?2:4);
        if (interval&&f>=captureStart&&f<captureEnd&&(f%interval==0||(versus&&(stateAge==6||stateAge==18||stateAge==30)))) {
            const auto name=std::to_string(f)+"_"+std::to_string(state[0])+"-"+std::to_string(state[1])+"-"+std::to_string(state[2]);
            capture(folder/(name+"_43.ppm"),narrow,384);
            if (mode!="plain") capture(folder/(name+"_169.ppm"),wide,512);
        }
        previous=state;
    }
    if (m.cpu.interpreted||m.soundCpu.interpreted) throw std::runtime_error("Unexpected interpreted instructions");
    std::cout<<assets->key()<<" "<<mode<<" "<<fields<<" fields, interpreted=0/0\n";
    return 0;
} catch (const std::exception& e) {
    std::cerr<<e.what()<<'\n';
    return 1;
}
