// Compare original name ink with complete, rigidly translated 16:9 name groups.
#include "../src/hyper_max_identity.h"
#define main existingHyperMaxSelectionMain
#include "hyper_max_select.cpp"
#undef main

int main(int argc,char **argv) try {
    if(argc!=3||sodium_init()<0)return 2;
    auto assets=std::make_shared<alpha::Assets>(argv[1]);Match match(assets,true);match.start();
    const auto menu=match.game.save();const Path out=argv[2];std::filesystem::create_directories(out);
    std::array<unsigned,64> grid{};for(unsigned cell=0;cell<64;++cell)grid[cell]=match.board().Read8((alpha::hyperMaxSelectorGrid+cell)^1);
    std::set<unsigned> found;unsigned failures=0,completed=0;
    for(unsigned cell=0;cell<64;++cell){
        const unsigned id=grid[cell];
        if(!(id<0x28||id==0x2d||id==0x2e)||!found.insert(id).second)continue;
        match.game.load(menu);auto &m=match.board();m.drawing=false;
        for(auto base:player){m.Write16(base+0x12,cell%8);m.Write16(base+0x16,cell/8);
            m.Write8(base+0x103,id);m.Write8(base+0x117,id);}
        check(match.fighter(0)==id&&match.fighter(1)==id,"Grid fixture did not select its native fighter ID");
        const rhk::net::Pads confirm{kPunch1,kPunch1};
        for(unsigned n=0;n<30&&!match.screen(6,4);++n)match.press(confirm,38);
        check(match.screen(6,4),"Name audit selection did not reach combat");
        for(unsigned n=0;n<600&&m.Read16(0xff800c)<4;++n)match.fields(1);
        match.fields(300);match.capture(out/(std::to_string(id)+"-wide.ppm"));
        const auto native=alpha::ReadAuthenticFrame(match.game);writeFrame(out/(std::to_string(id)+"-native.ppm"),native,384);
        auto &v=m.video;const auto placement=v.placeObject;const auto options=v.wide;const auto layers=v.layerMask;const bool keeps=v.placeObjectKeepsY,marked=v.markObjects;const auto predicate=v.panelObject;
        v.wide={};v.layerMask=1;v.placeObjectKeepsY=true;v.markObjects=true;v.panelObject=[](uint32_t,uint16_t){return true;};
        std::set<std::tuple<uint32_t,uint16_t,int,int>> objects;
        v.placeObject=[&](uint32_t tile,uint16_t attr,int &x,int &y){
            const int px=((x+((attr&0x80)?m.objectRegs[4]:0)+128-m.objectRegs[4])&0x3ff)-128;
            const int py=((y+16-((attr&0x80)?0:m.objectRegs[5]))&0x3ff)-16;
            if(tile>=0xa8000&&tile<0xbbe00)return false;
            const bool name=py<24&&(px<128||px>=256)&&alpha::hyper_max_hud::nameGlyph(tile,attr);
            objects.emplace(tile,attr,px,py);return name;
        };
        uint64_t compared=0,mismatch=0;std::vector<uint32_t> isolated(384*224);
        for(int y=0;y<44;++y){v.RenderLine(y,isolated.data()+y*384);
            for(int x=0;x<384;++x)if(isolated[y*384+x]&0x80000000u){
                if(x>=128&&x<256)continue;
                const int dest=x+(x<192?0:128);
                ++compared;if((isolated[y*384+x]&0xffffffu)!=(match.scene.picture().pixels[y*512+dest]&0xffffffu))++mismatch;
            }}
        v.placeObject=placement;v.wide=options;v.layerMask=layers;v.placeObjectKeepsY=keeps;v.markObjects=marked;v.panelObject=predicate;
        writeFrame(out/(std::to_string(id)+"-names.ppm"),isolated,384);
        std::ofstream meta(out/(std::to_string(id)+"-objects.csv"));meta<<"tile,attr,x,y\n";
        for(auto [tile,attr,x,y]:objects)meta<<std::hex<<tile<<','<<attr<<std::dec<<','<<x<<','<<y<<'\n';
        std::cout<<"NAME id="<<id<<" ink="<<compared<<" mismatch="<<mismatch<<'\n'<<std::flush;
        if(mismatch)++failures;
        check(compared,"No original name ink was sampled");
        ++completed;
    }
    check(completed==found.size()&&completed>=35,"Incomplete name audit coverage");
    std::cout<<"NAME_TOTAL fighters="<<completed<<" failures="<<failures<<'\n';return failures?1:0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
