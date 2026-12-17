#include "../third_party/cps2recomp/video/video.h"
#include "../third_party/cps2recomp/runtime/state.h"
#include <algorithm>
#include <iostream>
#include <set>
#include <stdexcept>

int main() try {
    using namespace cps2recomp;
    std::vector<uint8_t> graphics(256*128),ram(0x40000),objects(0x2000);
    uint32_t rng=19;
    auto next=[&](){rng=rng*1664525u+1013904223u;return rng;};
    for(auto& v:graphics)v=next()>>24;
    std::array<uint16_t,32> a{},b{};std::array<uint16_t,6> regs{};
    regs[4]=64;regs[5]=16;
    Video::Sources sources{graphics.data(),graphics.size(),ram.data(),a.data(),b.data(),regs.data(),{}};
    Video reference(sources),indexed(sources);
    reference.anthology=indexed.anthology=true;
    reference.layerMask=indexed.layerMask=1;
    indexed.indexObjectRows=true;
    for(unsigned palette=0;palette<32;++palette){
        std::array<uint16_t,15> colours{};
        for(unsigned pen=0;pen<15;++pen)colours[pen]=0xf000|((palette+pen)*97&0xfff);
        reference.SetObjectPalette(palette,colours);indexed.SetObjectPalette(palette,colours);
    }
    const auto word=[&](unsigned at,unsigned value){objects[at]=value>>8;objects[at+1]=value;};
    unsigned rows=0;std::set<uint32_t> colours;
    for(unsigned test=0;test<8;++test){
        for(unsigned n=0;n<800;++n){
            word(n*8,((next()>>8)&1023)|((n&7)<<13));
            word(n*8+2,(n<40?n*7:next())&1023);
            word(n*8+4,next()&255);
            word(n*8+6,(next()&255)|(test==2&&n==30?0x2000:0));
        }
        word(800*8+2,0x8000);
        reference.LatchObjects(objects.data());indexed.LatchObjects(objects.data());
        reference.wide.side=indexed.wide.side=test&1?64:0;
        auto place=[test](uint32_t code,uint16_t,int& x,int& y){x+=int(code%3)-1;if(test==3)y+=int(code%5)-2;return code%19!=0;};
        reference.placeObject=indexed.placeObject=place;
        reference.placeObjectKeepsY=indexed.placeObjectKeepsY=test!=3;
        reference.hideObject=indexed.hideObject=test==4?+[](uint32_t code,uint16_t){return code%7==0;}:nullptr;
        for(int line=0;line<224;++line){
            if(line%37==0)regs[5]=unsigned(line/37)*171;
            std::vector<uint32_t> old(reference.Width()),current(indexed.Width());
            reference.RenderLine(line,old.data());indexed.RenderLine(line,current.data());
            if(old!=current)throw std::runtime_error("Indexed object pixels differ from original scan");
            colours.insert(current.begin(),current.end());++rows;
        }
        std::vector<uint8_t> originalState,indexedState;
        Archive saveOriginal(originalState,true),saveIndexed(indexedState,true);
        reference.Serialize(saveOriginal);indexed.Serialize(saveIndexed);
        if(originalState!=indexedState)throw std::runtime_error("Derived index changed save format");
        indexed.Reset();Archive load(indexedState,false);indexed.Serialize(load);
        std::vector<uint32_t> old(reference.Width()),current(indexed.Width());
        reference.RenderLine(78,old.data());indexed.RenderLine(78,current.data());
        if(!load.Ok()||old!=current)throw std::runtime_error("Object row index became stale after load");
    }
    if(colours.size()<16)throw std::runtime_error("Object comparison did not exercise visible pixels");
    std::cout<<"VIDEO_OBJECT_ROW_INDEX_PASS raster_rows="<<rows<<" cases=8 colours="<<colours.size()<<" state_format_identical=true\n";
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
