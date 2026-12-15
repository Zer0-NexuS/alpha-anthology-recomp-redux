#include "scene_composition.h"
#include <sodium.h>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <map>
#include <set>
#include <tuple>

int main(int argc,char **argv) {
    if (argc != 5 || sodium_init() < 0) return 2;
    const auto assets = std::make_shared<alpha::Assets>(argv[1]);
    alpha::NativeGame game(assets);
    game.wideGameplay(true);
    alpha::WideScene scene;
    std::map<unsigned,rhk::net::Pads> input;
    for (std::ifstream file(argv[2]); file;) {
        unsigned tick=0,p1=0,p2=0;
        if (file >> std::dec >> tick >> std::hex >> p1 >> p2) input[tick]={p1,p2};
    }
    rhk::net::Pads pads{};
    unsigned capture = std::stoul(argv[3]);
    for (unsigned tick=0; tick<=capture; ++tick) {
        if (auto found=input.find(tick); found!=input.end()) pads=found->second;
        scene.step(game,pads);
        if (game.takeOriginalOptionRequest()) std::cout<<"OPTIONS REQUEST FIELD "<<tick<<"\n";
    }
    auto &machine=game.machine();
    auto &video=machine.video;
    std::cout<<std::dec<<"state "<<machine.Read16(0xff8000)<<' '<<machine.Read16(0xff8004)
             <<' '<<machine.Read16(0xff8008)<<" cursor "<<unsigned(machine.Read8(0xff4201))<<"\n";
    for (auto address : {0xFF8400,0xFF8800}) {
        for (auto offset : {4,5,0x12,0x16,0x5c,0x103,0x117})
            std::cout<<std::hex<<address+offset<<':'<<unsigned(machine.Read8(address+offset))<<' ';
        std::cout<<'\n';
    }
    auto writeImage=[](std::filesystem::path name,std::span<const uint32_t> pixels,int width){
        std::ofstream file(name,std::ios::binary);
        file<<"P6\n"<<width<<" 224\n255\n";
        for (auto pixel:pixels) {
            const char rgb[]={char(pixel),char(pixel>>8),char(pixel>>16)};
            file.write(rgb,3);
        }
    };
    std::filesystem::path out(argv[4]);
    writeImage(out.string()+".wide.ppm",scene.picture().pixels,alpha::wideWidth);
    writeImage(out.string()+".original.ppm",alpha::ReadAuthenticFrame(game),alpha::sourceWidth);
    const int regX=machine.objectRegs[4],regY=machine.objectRegs[5];
    std::set<std::tuple<int,int,unsigned,unsigned>> objects;
    video.placeObjectKeepsY=true;
    video.placeObject=[&](uint32_t tile,uint16_t attr,int &x,int &y) {
        const int sx=((x+((attr&0x80)?regX:0)+256-regX)&0x3ff)-256;
        const int sy=(y+((attr&0x80)?regY:0)+16-regY)&0x3ff;
        objects.emplace(sx,sy,tile,attr);
        return true;
    };
    std::array<uint32_t,alpha::wideWidth> row{};
    for (int y=0; y<224; ++y) video.RenderLine(y,row.data());
    for (const auto &[x,y,tile,attr]:objects) {
        std::cout<<"OBJ "<<std::dec<<x<<' '<<y<<' '<<std::hex<<tile<<' '<<attr<<'\n';
    }
}
