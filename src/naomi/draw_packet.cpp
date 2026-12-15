#include "draw_packet.h"
#include "render_mode.h"
#include <algorithm>
#include <bit>
#include <cmath>
#include <stdexcept>

namespace alpha::naomi {
std::vector<DrawCommand> prepare_full224_geometry(std::span<const DrawCommand> original){
    std::vector<DrawCommand> out;out.reserve(original.size());
    const auto x=[](float n){return std::round(n*float(fullWidth)/originalWidth);};
    const auto y=[](float n){return std::round((n-pictureTop)*float(fullHeight)/pictureHeight);};
    for(auto c:original){
        if(c[4]>=2){c[5]=unsigned(std::clamp(x(float(c[5])),0.f,float(fullWidth)));c[7]=unsigned(std::clamp(x(float(c[7])),0.f,float(fullWidth)));c[6]=unsigned(std::clamp(y(float(c[6])),0.f,float(fullHeight)));c[8]=unsigned(std::clamp(y(float(c[8])),0.f,float(fullHeight)));}
        float x0=float(fullWidth),y0=float(fullHeight),x1=0,y1=0;
        for(unsigned v=0;v<3;++v){auto at=16+7*v;float px=x(std::bit_cast<float>(c[at])),py=y(std::bit_cast<float>(c[at+1]));
            c[at]=std::bit_cast<std::uint32_t>(px);c[at+1]=std::bit_cast<std::uint32_t>(py);
            x0=std::min(x0,px);x1=std::max(x1,px);y0=std::min(y0,py);y1=std::max(y1,py);
        }
        c[11]=unsigned(std::clamp(x0,0.f,float(fullWidth)));c[13]=unsigned(std::clamp(x1,0.f,float(fullWidth)));c[12]=unsigned(std::clamp(y0,0.f,float(fullHeight)));c[14]=unsigned(std::clamp(y1,0.f,float(fullHeight)));
        if(c[11]<c[13]&&c[12]<c[14])out.push_back(c);
    }return out;
}
std::vector<DrawCommand> prepare_geometry(const dream::render::Frame& frame,unsigned width,unsigned height) {
    if(!width||!height||width>2048||height>1024||frame.dropped_vertices||frame.unknown_parameters||!frame.modifiers.empty())
        throw std::runtime_error("Unsupported NAOMI geometry packet");
    struct Item {const dream::render::Polygon* p;float depth;unsigned flags;};
    std::vector<Item> order;
    auto append=[&](unsigned list,unsigned flags){
        for(const auto& p:frame.lists[list]) {
            if(p.first>frame.vertices.size()||p.count>frame.vertices.size()-p.first||p.count<3)
                throw std::runtime_error("NAOMI triangle strip exceeds vertex packet");
            float z=0;for(unsigned i=0;i<p.count;++i)z=std::max(z,frame.vertices[p.first+i].z);
            order.push_back({&p,z,flags});
        }
    };
    append(0,0);append(4,2);auto translucent=order.size();append(2,1);
    if(!frame.lists[1].empty()||!frame.lists[3].empty())throw std::runtime_error("Unhandled NAOMI modifier list");
    std::stable_sort(order.begin()+translucent,order.end(),[](auto& a,auto& b){return a.depth<b.depth;});
    std::vector<DrawCommand> out;
    for(auto item:order) {
        const auto& p=*item.p;
        if(p.pcw&8u) {
            const unsigned format=(p.tcw>>27)&7u;
            if(format==4||format==7)throw std::runtime_error("Unhandled NAOMI texture format");
            if((p.tcw&0x80000000u)&&((p.tsp&7u)!=((p.tsp>>3)&7u)))
                throw std::runtime_error("Non-square NAOMI mipmap");
        }
        if(p.tsp1!=0xffffffffu||p.tcw1!=0xffffffffu)throw std::runtime_error("Unhandled NAOMI second-volume polygon");
        for(unsigned i=2;i<p.count;++i) {
            unsigned index[3]={p.first+i-2,p.first+i-1,p.first+i};
            if(i&1)std::swap(index[0],index[1]);
            DrawCommand c{};c[0]=p.pcw;c[1]=p.isp;c[2]=p.tsp;c[3]=p.tcw;
            c[4]=p.tile_clip;c[5]=p.clip_x0;c[6]=p.clip_y0;c[7]=p.clip_x1;c[8]=p.clip_y1;c[9]=item.flags;
            c[10]=dream::render::polygon_tiles(frame,p)?0u:1u;
            float x0=float(width),y0=float(height),x1=0,y1=0;
            for(unsigned j=0;j<3;++j) {
                const auto& v=frame.vertices[index[j]];
                if(!std::isfinite(v.x)||!std::isfinite(v.y)||!std::isfinite(v.z)||!std::isfinite(v.u)||!std::isfinite(v.v))
                    throw std::runtime_error("Non-finite NAOMI drawing vertex");
                unsigned at=16+j*7;float values[]={v.x,v.y,v.z,v.u,v.v};
                for(unsigned k=0;k<5;++k)c[at+k]=std::bit_cast<std::uint32_t>(values[k]);
                c[at+5]=v.base;c[at+6]=v.offset;
                x0=std::min(x0,v.x);y0=std::min(y0,v.y);x1=std::max(x1,v.x);y1=std::max(y1,v.y);
            }
            c[11]=unsigned(std::clamp(std::floor(x0),0.f,float(width)));
            c[12]=unsigned(std::clamp(std::floor(y0),0.f,float(height)));
            c[13]=unsigned(std::clamp(std::ceil(x1),0.f,float(width)));
            c[14]=unsigned(std::clamp(std::ceil(y1),0.f,float(height)));
            if(c[11]<c[13]&&c[12]<c[14])out.push_back(c);
        }
    }
    if(out.size()>65536)throw std::runtime_error("NAOMI triangle packet exceeds limit");
    return out;
}

std::vector<std::uint32_t> prepare_tiles(std::span<const DrawCommand> commands,unsigned width,unsigned height) {
    const unsigned columns=(width+15)/16,rows=(height+15)/16,count=columns*rows;
    std::vector<std::vector<std::uint32_t>> buckets(count);
    for(unsigned n=0;n<commands.size();++n) {
        const auto& c=commands[n];
        if(c[11]>=c[13]||c[12]>=c[14]||c[13]>width||c[14]>height)throw std::runtime_error("Invalid NAOMI triangle bounds");
        for(unsigned y=c[12]/16;y<=(c[14]-1)/16;++y)
            for(unsigned x=c[11]/16;x<=(c[13]-1)/16;++x)buckets[y*columns+x].push_back(n);
    }
    std::vector<std::uint32_t> out(count*2);
    for(unsigned i=0;i<count;++i){out[i*2]=unsigned(out.size());out[i*2+1]=unsigned(buckets[i].size());out.insert(out.end(),buckets[i].begin(),buckets[i].end());}
    if(out.size()>16777216)throw std::runtime_error("NAOMI tile packet exceeds GPU buffer limit");
    return out;
}
}
