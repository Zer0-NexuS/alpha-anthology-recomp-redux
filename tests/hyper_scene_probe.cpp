// Read-only renderer inspection from an actual saved native frame.
#include "../src/native_game.h"
#include "../src/state_with_frame.h"
#include <fstream>
#include <iostream>
#include <set>
#include <tuple>

int main(int argc,char **argv)try{
    if(argc!=4)return 2;
    auto assets=std::make_shared<alpha::Assets>(argv[1]);
    if(!assets->hyper)throw std::runtime_error("HYPER input required");
    alpha::NativeGame game(assets);
    std::ifstream f(argv[2],std::ios::binary);
    const std::vector<uint8_t> file((std::istreambuf_iterator<char>(f)),{});
    game.load(alpha::DecodeStateWithFrame(file).state);
    const auto before=game.save();auto &m=game.machine();
    std::set<std::tuple<uint32_t,uint16_t,int,int>> objects;
    m.video.placeObject=[&](uint32_t tile,uint16_t attr,int &x,int &y){objects.emplace(tile,attr,x,y);return true;};
    std::array<uint32_t,384> line;
    for(int y=0;y<224;++y)m.video.RenderLine(y,line.data());
    m.video.placeObject={};
    std::ofstream out(argv[3]);
    out<<"{\"phase\":["<<m.Read16(0xff8000)<<","<<m.Read16(0xff8004)<<","<<m.Read16(0xff8008)<<"],\"objects\":[";
    bool comma=false;
    for(auto [tile,attr,x,y]:objects){
        if(comma)out<<',';comma=true;
        const int px=((x+((attr&0x80)?m.objectRegs[4]:0)+64-m.objectRegs[4])&0x3ff)-64;
        const int py=((y+((attr&0x80)?m.objectRegs[5]:0)+16-m.objectRegs[5])&0x3ff)-16;
        out<<"{\"tile\":"<<tile<<",\"attr\":"<<attr<<",\"x\":"<<px<<",\"y\":"<<py<<"}";
    }
    out<<"],\"scroll_planes\":[";
    for(unsigned plane=0;plane<3;++plane){
        if(plane)out<<',';
        const auto base=(uint32_t(m.cpsA[1+plane])*256)&~0x3fffu&0x3ffffu;
        out<<"{\"base\":"<<base<<",\"scroll_x\":"<<m.cpsA[6+2*plane]<<",\"scroll_y\":"<<m.cpsA[7+2*plane]<<",\"tiles\":[";
        for(unsigned row=0;row<64;++row)for(unsigned col=0;col<64;++col){
            if(row||col)out<<',';
            const unsigned index=plane==0?(row&31)+(col<<5)+((row&32)<<6):plane==1?(row&15)+(col<<4)+((row&48)<<6):(row&7)+(col<<3)+((row&56)<<6);
            const auto p=(base+4*index)%m.videoRam.size();
            out<<'['<<((m.videoRam[p]<<8)|m.videoRam[p+1])<<','<<((m.videoRam[p+2]<<8)|m.videoRam[p+3])<<']';
        }
        out<<"]}";
    }
    out<<"]}\n";if(!out)throw std::runtime_error("Probe write failed");
    if(game.save()!=before)throw std::runtime_error("Read-only probe changed game state");
    std::cout<<"Read-only HYPER frame probe: objects="<<objects.size()<<" three complete tile maps; state unchanged\n";
    return 0;
}catch(const std::exception &e){std::cerr<<e.what()<<'\n';return 1;}
