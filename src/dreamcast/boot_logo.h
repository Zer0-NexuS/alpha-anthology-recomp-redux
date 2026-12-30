#pragma once
#include "../naomi/draw_packet.h"
#include <algorithm>
#include <bit>
#include <cmath>
namespace alpha::dreamcast {
// In this startup pass the backing quad extends well offscreen. Its nearest
// vertex is closer than the lettering but lies outside the lettering's bounds.
// Compare reciprocal depth at all vertices of both halves of the logo.
inline bool orderBootLogo(std::span<naomi::DrawCommand> stream){
    if(stream.size()<8)return false;
    auto p=stream.last(8);
    constexpr unsigned map=0x8804a800u;
    if(p[0][3]!=map)return false;
    for(unsigned j=0;j<8;++j){
        auto& c=p[j];
        if(c[9]!=1 || c[1]!=0xc8800000u || c[2]!=0x9411a4edu)return false;
        if(j<4){
            if(c[0]!=0x828c000au || c[3]!=map)return false;
        }else if(c[0]!=0x828c0002u)return false;
        for(unsigned k:{21,28,35})
            if((c[k]&0xffffffu)!=0xffffffu || (j<6 && (c[k]>>24)!=255u))return false;
        if(j>=6 && (c[18]!=c[25] || c[18]!=c[32]))return false;
    }
    auto f=[](unsigned x){return static_cast<double>(std::bit_cast<float>(x));};
    for(auto& c:p.subspan(4,2)){
        double x=f(c[16]),y=f(c[17]),z=f(c[18]);
        double ax=f(c[23])-x,ay=f(c[24])-y,az=f(c[25])-z;
        double bx=f(c[30])-x,by=f(c[31])-y,bz=f(c[32])-z;
        double area=ax*by-ay*bx;
        if(std::abs(area)<1e-9)return false;
        double dx=(az*by-ay*bz)/area,dy=(ax*bz-az*bx)/area;
        for(const auto& face:p.first(4))for(unsigned v:{16,23,30}){
            double back=z+dx*(f(face[v])-x)+dy*(f(face[v+1])-y);
            if(!(back>0 && back<f(face[v+2])))return false;
        }
    }
    // Keep the separate full-screen flash and fade at the front.
    std::rotate(p.begin(),p.begin()+4,p.begin()+6);
    return true;
}
}
