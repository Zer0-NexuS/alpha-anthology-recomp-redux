// Cold original-controller roster audit. Full raster reference uses native
// palette roles, including the fixed grid, rather than player tile ranges.
#include "../src/scene_composition.h"
#include <sodium.h>
#include <fstream>
#include <iostream>
#include <map>
#include <set>
#include <sstream>

static void need(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}
static void ppm(const std::filesystem::path& p,const std::vector<uint32_t>& image){
    std::ofstream f(p,std::ios::binary);f<<"P6\n512 224\n255\n";
    for(auto pixel:image){char rgb[]{char(pixel),char(pixel>>8),char(pixel>>16)};f.write(rgb,3);}
}

int main(int argc,char** argv)try{
    if(argc<4||argc>5||sodium_init()<0)return 2;
    const bool negative=argc==5&&std::string(argv[4])=="--expect-failure";
    auto assets=std::make_shared<alpha::Assets>(argv[1]);need(assets->gold,"Gold is required");
    const std::filesystem::path scripts=argv[2],out=argv[3];std::filesystem::create_directories(out);
    unsigned cases=0,failed=0;uint64_t pixels=0;std::set<unsigned> allForms;
    std::ofstream report(out/"roster.tsv");report<<"base\tcycle\tform\tgrid_pixels\tportrait_pixels\tactor_pixels\tname_pixels\tdifferences\n";
    for(unsigned base=0;base<18;++base){
        std::ifstream f(scripts/(std::to_string(base)+".txt"));need(bool(f),"Missing original-controller route");
        std::map<unsigned,rhk::net::Pads> timeline;std::string line;unsigned confirm=~0u;
        while(std::getline(f,line)){
            std::istringstream row(line);unsigned field,a,b;
            if(row>>field>>std::hex>>a>>b){timeline[field]={a,b};if(field>=560&&(a&16)&&(b&16))confirm=std::min(confirm,field);}
        }
        need(confirm!=~0u,"Missing original selection confirmation");
        alpha::NativeGame game(assets);game.wideGameplay(true);game.machine().drawing=false;
        rhk::net::Pads pads{};
        for(unsigned field=0;field<confirm-1;++field){if(auto it=timeline.find(field);it!=timeline.end())pads=it->second;game.step(pads);}
        auto& m=game.machine();need(m.Read8(0xff8483)==base&&m.Read8(0xff8883)==base,"Cold controller route reached a different character");
        std::set<unsigned> seen;
        for(unsigned cycle=0;cycle<16;++cycle){
            const unsigned form=m.Read8(0xff8483);need(form==m.Read8(0xff8883),"Original form cycles differ between players");
            auto nextForm=[&]{m.drawing=false;for(unsigned field=0;field<20;++field)game.step(field<3?rhk::net::Pads{0x400,0x400}:rhk::net::Pads{});};
            // Shin Akuma requires five original Start taps. Repeated IDs
            // before the fifth tap are not the end of the native cycle.
            if(!seen.insert(form).second){nextForm();continue;}
            allForms.insert(form);std::vector<uint32_t> expected(512*224);std::vector<uint8_t> kind(512*224);
            std::set<std::tuple<uint32_t,uint16_t,int,int>> objects;
            m.drawing=true;m.video.markObjects=true;m.video.markLayers=0;m.video.panelObject=[](uint32_t,uint16_t){return true;};
            alpha::WideScene scene;
            scene.step(game,{},[&](int y){
                auto& v=m.video;const auto oldWide=v.wide;const auto oldPlace=v.placeObject;const bool oldKeeps=v.placeObjectKeepsY;
                const auto oldPanel=v.panelObject;
                v.wide={};v.wide.side=64;v.placeObjectKeepsY=true;
                const int regX=m.objectRegs[4];
                // Original selection palettes0/1 are the two preview actors;
                // 2..4/5..7 are their portraits. Grid icons use8..25.
                // Native label palettes also change for EX/Evil forms.
                v.placeObject=[&](uint32_t tile,uint16_t attr,int& x,int& objectY){
                    objects.emplace(tile,attr,x,objectY);const unsigned p=attr&31;
                    const bool shadow=tile>=0x16a60&&tile<0x16a70;
                    const bool name=tile>=0x69400&&tile<0x69640;
                    const bool cammyName=tile>=0x6aea6&&tile<0x6aeac;
                    const int nativeX=((x+((attr&128)?regX:0)+64-regX)&1023)-64;
                    if(p<=1&&!shadow)x+=p==0?-64:64;
                    else if(p>=2&&p<=7&&tile>=0x69000)x+=p<=4?-64:64;
                    else if(shadow||name||cammyName)x+=nativeX<192?-64:64;
                    return true;
                };
                std::array<uint32_t,512> row;v.RenderLine(y,row.data());
                std::copy(row.begin(),row.end(),expected.begin()+y*512);
                // Group masks are rendered independently at the same raster
                // palette/priority. The final full-image comparison also
                // covers all fixed UI pixels and their original overlap.
                const auto place=v.placeObject;
                for(unsigned group=1;group<=4;++group){
                    v.placeObject=[&,group](uint32_t tile,uint16_t attr,int& x,int& objectY){
                        const auto p=attr&31;bool selected=false;
                        if(group==1)selected=tile>=0x21ccc&&tile<0x21d35&&p>=8&&p<=25;
                        if(group==2)selected=p>=2&&p<=7&&tile>=0x69000;
                        if(group==3)selected=p<=1&&!(tile>=0x16a60&&tile<0x16a70);
                        if(group==4)selected=(tile>=0x69400&&tile<0x69640)||(tile>=0x6aea6&&tile<0x6aeac);
                        return selected&&place(tile,attr,x,objectY);
                    };
                    const unsigned layers=v.layerMask;v.layerMask=1;v.RenderLine(y,row.data());v.layerMask=layers;
                    for(unsigned x=0;x<512;++x)if(row[x]&0x40000000u)kind[y*512+x]=group;
                }
                v.wide=oldWide;v.placeObject=oldPlace;v.placeObjectKeepsY=oldKeeps;v.panelObject=oldPanel;
            });
            need(m.Read16(0xff8000)==2&&m.Read16(0xff8004)==2,"Reference capture left native selection");
            unsigned counts[5]{},bad=0,gridBad=0;
            for(unsigned i=0;i<expected.size();++i){counts[kind[i]]++;if((expected[i]&0xffffff)!=(scene.picture().pixels[i]&0xffffff)){bad++;if(kind[i]==1)gridBad++;}}
            const bool complete=counts[1]>5000&&counts[2]>5000&&counts[3]>256&&counts[4]>64;
            std::ofstream inventory(out/(std::to_string(base)+"-"+std::to_string(cycle)+"-objects.txt"));
            for(auto[t,a,x,y]:objects)inventory<<std::hex<<t<<' '<<a<<std::dec<<' '<<x<<' '<<y<<'\n';
            const auto label=std::to_string(base)+"-"+std::to_string(cycle)+"-"+std::to_string(form);
            ppm(out/(label+"-actual.ppm"),scene.picture().pixels);ppm(out/(label+"-expected.ppm"),expected);
            report<<base<<'\t'<<cycle<<'\t'<<form<<'\t'<<counts[1]<<'\t'<<counts[2]<<'\t'<<counts[3]<<'\t'<<counts[4]<<'\t'<<bad<<'\n';report.flush();
            std::cout<<"ROSTER_CASE base="<<base<<" cycle="<<cycle<<" form="<<form<<" grid_pixels="<<counts[1]<<" portrait_pixels="<<counts[2]<<" actor_pixels="<<counts[3]<<" name_pixels="<<counts[4]<<" differences="<<bad<<" grid_differences="<<gridBad<<std::endl;
            cases++;pixels+=expected.size();failed+=bad!=0||!complete;
            if(!complete)std::cout<<"INCOMPLETE_REFERENCE base="<<base<<" form="<<form<<" grid="<<counts[1]<<" portraits="<<counts[2]<<" actors="<<counts[3]<<" names="<<counts[4]<<std::endl;
            need(!m.cpu.interpreted&&!m.soundCpu.interpreted,"Unexpected interpreted instructions");
            nextForm();
        }
    }
    std::cout<<"ROSTER_SUMMARY cases="<<cases<<" unique_forms="<<allForms.size()<<" compared_pixels="<<pixels<<" failed="<<failed<<" native_ids=";
    for(auto form:allForms)std::cout<<form<<',';std::cout<<" original_controller=true cold_routes=18 players=2 RAM_assist=false resumed=false interpreted=0/0\n";
    need(allForms.size()==30&&!allForms.contains(19),"Original controller audit missed a native Gold form");
    if(negative)need(failed==cases,"Known broken grid failed to reject every roster route");
    else need(!failed,"Full native roster composition differs");
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
