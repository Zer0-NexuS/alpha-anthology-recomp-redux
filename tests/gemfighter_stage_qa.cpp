#include "scene_composition.h"
#include "gemfighter_widescreen.h"
#include <sodium.h>
#include <algorithm>
#include <array>
#include <fstream>
#include <iostream>
#include <map>
#include <sstream>
using Pads = rhk::net::Pads;
using Path = std::filesystem::path;

struct Shot {
    unsigned field=0;
    int camera=0;
    int span=0;
    std::vector<uint32_t> pixels;
};
void require(bool ok,const char* msg) {
    if(!ok)throw std::runtime_error(msg);
}
void ppm(const Path& path,const Shot& shot,int width) {
    require(shot.pixels.size()==size_t(width)*224,"Missing capture");
    std::ofstream out(path,std::ios::binary);
    out<<"P6\n"<<width<<" 224\n255\n";
    for(auto p:shot.pixels) {
        const char pixel[]{char(p),char(p>>8),char(p>>16)};
        out.write(pixel,3);
    }
    require(bool(out),"Capture write failed");
}
int edgeSpan(const std::vector<uint32_t>& pixels,int w,uint32_t color) {
    int result=0;
    for(int y=0;y<224;++y) {
        auto begin=pixels.begin()+y*w,end=begin+w;
        auto equal=[color](uint32_t p){return (p&0xffffff)==color;};
        int left=int(std::find_if_not(begin,end,equal)-begin);
        int right=int(std::find_if_not(std::make_reverse_iterator(end),
                                      std::make_reverse_iterator(begin),equal)-std::make_reverse_iterator(end));
        result=std::max({result,left,right});
    }
    return result;
}
Pads combatPads(unsigned n) {
    if(n>=130&&n<505)return {2u,2u};
    if(n>=505&&n<543)return {10u,10u};
    if(n>=567&&n<572)return {0x10u,0x20u};
    if(n>=630&&n<1090)return {1u,1u};
    if(n>=1090&&n<1128)return {9u,9u};
    if(n>=1160&&n<1165)return {0x20u,0x10u};
    if(n>=1225&&n<1600)return {2u,2u};
    if(n>=1600&&n<1637)return {10u,10u};
    if(n>=1664&&n<1668)return {0x10u,0x20u};
    return {};
}
int main(int argc,char** argv) try {
    require(argc==6&&sodium_init()>=0,"Usage: sweep data boot-inputs output stage mode");
    auto assets=std::make_shared<alpha::Assets>(argv[1]);
    require(assets->gemfighter,"Expected pinned Gem Fighter assets");
    const Path output=argv[3];
    const unsigned target=std::stoul(argv[4]);
    const bool wide=std::string(argv[5])=="16x9";
    const int width=wide?512:384;
    require(target<8,"Invalid stage");
    std::filesystem::create_directories(output);
    std::ifstream input(argv[2]);
    require(bool(input),"Missing replay input");
    std::map<unsigned,Pads> boot;
    std::string row;
    while(std::getline(input,row)){
        std::istringstream s(row);
        unsigned frame;Pads p;
        if(s>>frame>>std::hex>>p.p1>>p.p2)boot[frame]=p;
    }
    alpha::NativeGame game(assets);
    game.wideGameplay(wide);
    auto& m=game.machine();
    m.drawing=false;
    Pads pad{};
    const auto live=[&]{
        return m.Read16(0xff8000)==2&&m.Read16(0xff8004)==4&&
            m.Read16(0xff8008)==4&&m.Read16(0xff800c)==6;
    };
    unsigned field=0;
    while(field<2200&&!live()){
        if(auto next=boot.find(field);next!=boot.end())pad=next->second;
        game.step(pad);
        ++field;
    }
    require(live(),"Native menu did not reach a live versus match");
    if(alpha::gemfighter::Stage(m)!=target){
        std::cerr<<"Wanted stage "<<target<<", loaded "<<alpha::gemfighter::Stage(m)
                 <<", pending "<<m.Read16(0xff5414)/2<<"\n";
        return 5;
    }
    require(m.Read8(0xff879f)==0&&m.Read8(0xff8b9f)==0,"Both fighters must be human-controlled");

    m.drawing=true;
    alpha::WideScene scene;
    const std::array<std::string,3> positions{"left","center","right"};
    std::array<Shot,3> captures;
    std::array<int,3> rank{9999,9999,9999};
    Shot worstEdge;
    std::ofstream trace(output/"fields.csv");
    trace<<"field,relative,camera,p1x,p2x,p1y,p2y,page,scroll1_x,scroll1_step,edge_backdrop_rgb_span\n";
    int minCamera=9999,maxCamera=-9999,maxScroll=0,previous=0,previousPage=-1;
    unsigned pageChanges=0,changesCaptured=0,allLines=0;
    std::vector<char> bytes(size_t(width)*224*3);
    for(unsigned n=0;n<1880;++n,++field){
        pad=combatPads(n);
        if(wide){
            scene.step(game,pad);
            if(scene.stageLines()==224)++allLines;
        }else game.step(pad);
        require(live()&&alpha::gemfighter::Stage(m)==target,"Replay left the requested live stage");
        auto pixels=wide?scene.picture().pixels:alpha::ReadAuthenticFrame(game);
        const int camera=m.Read16(0xff82a2);
        const int p1x=int16_t(m.Read16(0xff8412)), p2x=int16_t(m.Read16(0xff8812));
        const int p1y=int16_t(m.Read16(0xff8416)), p2y=int16_t(m.Read16(0xff8816));
        const int page=m.cpsA[1];
        const int x=int16_t(m.cpsA[6])+64+
            (page==alpha::gemfighter::secondScrollPage?alpha::gemfighter::ScrollOnePageOrigin(target):0);
        const int step=n?std::abs(x-previous):0;
        const auto mask=m.video.layerMask;
        m.video.layerMask=0;
        std::array<uint32_t,cps2recomp::Video::kMaxWidth> backdrop{};
        m.video.RenderLine(0,backdrop.data());
        m.video.layerMask=mask;
        const int span=edgeSpan(pixels,width,backdrop[0]&0xffffff);
        if(n&&page!=previousPage){
            ++pageChanges;
            if(changesCaptured<4){
                ppm(output/("page-"+std::to_string(field)+".ppm"),{field,camera,span,pixels},width);
                ++changesCaptured;
            }
        }
        previous=x;
        previousPage=page;
        minCamera=std::min(minCamera,camera);
        maxCamera=std::max(maxCamera,camera);
        maxScroll=std::max(maxScroll,step);
        if(worstEdge.pixels.empty()||span>worstEdge.span)worstEdge={field,camera,span,pixels};
        trace<<field<<','<<n<<','<<camera<<','<<p1x<<','<<p2x<<','<<p1y<<','<<p2y<<','<<page<<','<<x<<','<<step<<','<<span<<'\n';
        // Rested images near the left and right endpoints and at round center.
        const int index=n>=435&&n<500?0:n==90?1:n>=1020&&n<1086?2:-1;
        if(index>=0){
            const int desired=index==0?(wide?64:0):index==1?128:(wide?192:256);
            const int candidate=std::abs(camera-desired)*10+std::abs(int(n)-(index==0?474:index==1?90:1050));
            if(candidate<rank[index]){
                rank[index]=candidate;
                captures[index]={field,camera,span,pixels};
            }
        }
        if(n==517||n==1102)
            ppm(output/(n==517?"left-jump.ppm":"right-jump.ppm"),{field,camera,span,pixels},width);
        for(size_t i=0;i<pixels.size();++i){
            const auto p=pixels[i];
            bytes[3*i]=char(p);bytes[3*i+1]=char(p>>8);bytes[3*i+2]=char(p>>16);
        }
        std::cout.write(bytes.data(),bytes.size());
    }
    require(bool(std::cout)&&bool(trace),"Replay capture stream failed");
    require(!m.cpu.interpreted&&!m.soundCpu.interpreted,"An interpreted block was observed");
    require(!wide||allLines==1880,"Incomplete 16:9 raster composition");
    std::ofstream summary(output/"summary.txt");
    summary<<"stage "<<target<<" mode "<<argv[5]<<" fields 1880 camera "<<minCamera<<' '<<maxCamera
           <<" max_scroll1_step "<<maxScroll<<" page_changes "<<pageChanges<<" max_edge_backdrop_rgb_span "
           <<worstEdge.span<<" interpreted_main "<<m.cpu.interpreted<<" interpreted_sound "<<m.soundCpu.interpreted<<'\n';
    for(unsigned i=0;i<3;++i){
        ppm(output/(positions[i]+".ppm"),captures[i],width);
        summary<<positions[i]<<' '<<captures[i].field<<' '<<captures[i].camera<<'\n';
    }
    ppm(output/"max-edge-backdrop.ppm",worstEdge,width);
    summary<<"max_edge_field "<<worstEdge.field<<'\n';
    std::cerr<<"Stage "<<target<<" "<<argv[5]<<" camera "<<minCamera<<".."<<maxCamera
             <<" scroll1 delta "<<maxScroll<<" edge span "<<worstEdge.span<<"\n";
} catch(const std::exception& error){
    std::cerr<<error.what()<<"\n";
    return 4;
}
