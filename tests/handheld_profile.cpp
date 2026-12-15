#include "../src/handheld_profile.h"
#include <array>
#include <fstream>
#include <iostream>
#include <cmath>

int main(int argc,char **argv)try{
    unsigned checked=0;
    for(const auto &p:{alpha::gbaAlpha3,alpha::gbcAlpha}){
        for(auto [width,height]:std::array<std::pair<int,int>,5>{{{640,360},{1280,720},{1920,1080},{2560,1440},{3840,2160}}}){
            const auto l=alpha::handheldLayout(p,width,height);
            if(l.game.w!=p.width*l.scale||l.game.h!=p.height*l.scale||l.game.x!=(width-l.game.w)/2)throw std::runtime_error("Noninteger game viewport");
            // Independent source references: GBA .info center is (960,470),
            // GBC alpha aperture center rounds to (960,497) at 1920x1080.
            const double sourceCenterY=std::string_view(p.key)=="gba-alpha3"?470:497;
            const double projected=l.bezel.y+sourceCenterY*l.bezel.h/1080.;
            if(std::abs(l.game.y+l.game.h/2.-projected)>1.)throw std::runtime_error("Game is not aligned with the supplied bezel aperture");
            if(l.bezel.w*p.bezelHeight!=l.bezel.h*p.bezelWidth||l.bezel.x<0||l.bezel.y<0||l.bezel.x+l.bezel.w>width||l.bezel.y+l.bezel.h>height)throw std::runtime_error("Distorted or clipped bezel");
            ++checked;
        }
    }
    const auto gba=alpha::handheldLayout(alpha::gbaAlpha3,1920,1080),gbc=alpha::handheldLayout(alpha::gbcAlpha,1920,1080);
    if(gba.scale!=5||gba.game.x!=360||gba.game.y!=70||gba.game.w!=1200||gba.game.h!=800||gbc.scale!=6||gbc.game.x!=480||gbc.game.y!=65||gbc.game.w!=960||gbc.game.h!=864||gba.bezel.w!=1920||gba.bezel.h!=1080||gbc.bezel.w!=1920||gbc.bezel.h!=1080)throw std::runtime_error("1080p viewport reference mismatch");
    if(argc==6){
        const auto *p=alpha::handheldProfile(argv[1]);if(!p)throw std::runtime_error("Unknown handheld");
        std::filesystem::path runtime=argv[2],prefs=argv[3];std::filesystem::create_directories(prefs);
        for(const char *name:{"saves","states","screenshots","system"})std::filesystem::create_directories(prefs/name);
        auto l=alpha::handheldLayout(*p,std::stoi(argv[4]),std::stoi(argv[5]));
        std::ofstream(prefs/"retroarch.cfg")<<alpha::handheldConfig(*p,l,runtime,prefs);
        std::ofstream(prefs/"overlay.cfg")<<alpha::handheldOverlayConfig(*p,l,runtime);
    }else if(argc!=1)throw std::runtime_error("Usage: check [game runtime preferences width height]");
    std::cout<<"Handheld geometry: "<<checked<<" output/profile cases; square integer source pixels and uniform centered bezels; 1080p GBA 5x, GBC 6x.\n";
    return 0;
}catch(const std::exception &e){std::cerr<<e.what()<<"\n";return 1;}
