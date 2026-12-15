#pragma once
extern "C" {
#include <psprecomp/render.h>
}
#include <algorithm>
#include <span>
#include <array>
namespace alpha::max {
inline constexpr unsigned gameTarget=0x04088000u;
// Logical game coordinates 0..383 previously landed at target x=48. The
// 512-column canvas places that same area at x=64, with 64 new columns per
// side. UVs and sprite sizes retain their original units.
inline void nativeCanvas(std::span<psp_vertex> vertices,psp_draw_state& state,unsigned target,bool wide){
    if(!wide||vertices.empty())return;
    // The original final PSP composite samples the central game picture at
    // u=48..432. Retain that compatibility image for the game's own consumers
    // after the native canvas moves the same picture to u=64..448. The Windows
    // player presents the native canvas directly.
    if((target==0x04000000u||target==0x04044000u)&&state.tex_enable&&
       (state.tex_addr&0x3fffffffu)==gameTarget&&state.tex_fmt==PSP_TPSM_5551&&state.tex_bw==512){
        float lo=vertices.front().u,hi=lo,top=vertices.front().v,bottom=top;
        for(const auto& p:vertices){lo=std::min(lo,p.u);hi=std::max(hi,p.u);top=std::min(top,p.v);bottom=std::max(bottom,p.v);}
        if(lo==48&&hi==432&&top==0&&bottom==224)for(auto& p:vertices)p.u+=16;
    }
    if(target!=gameTarget)return;
    auto minX=vertices.front().x,maxX=minX,minY=vertices.front().y,maxY=minY;
    for(const auto& v:vertices){minX=std::min(minX,v.x);maxX=std::max(maxX,v.x);minY=std::min(minY,v.y);maxY=std::max(maxY,v.y);}
    const bool fullClear=state.clear&&minX<=48&&maxX>=432&&minY<=0&&maxY>=224;
    for(auto& v:vertices){
        if(fullClear&&v.x==minX)v.x=0;
        else if(fullClear&&v.x==maxX)v.x=512;
        else v.x+=16;
    }
    if(state.sc_x0==0&&state.sc_x1>=479){state.sc_x0=0;state.sc_x1=511;}
    else{state.sc_x0=std::clamp(state.sc_x0+16,0,511);state.sc_x1=std::clamp(state.sc_x1+16,0,511);}
    state.sc_y1=std::min(state.sc_y1,223);
}
// Extend full-view rectangles with their own edge column. This emits geometry;
// palette lookup, texel decoding, shading and blending remain GPU operations.
// Match the supplied native reference's rectangle rule, using 64-pixel sides.
template<class Emit>
void nativeMargins(std::span<const psp_vertex> vertices,int primitive,const psp_draw_state& state,unsigned target,bool wide,Emit emit){
    if(!wide||target!=gameTarget||state.clear)return;
    auto rectangle=[&](const std::array<psp_vertex,4>& v){
        int left=v[0].x,right=left;
        for(const auto& p:v){left=std::min(left,p.x);right=std::max(right,p.x);}
        if(left>48||right<432)return;
        for(const auto& p:v)if(p.x!=left&&p.x!=right)return;
        for(unsigned side=0;side<2;++side){
            if(side?right>=496:left<=-16)continue;
            const int edge=side?right:left,otherEdge=side?left:right;
            const psp_vertex *top=nullptr,*bottom=nullptr,*other=nullptr;
            for(const auto& p:v){if(p.x==edge){if(!top||p.y<top->y)top=&p;if(!bottom||p.y>bottom->y)bottom=&p;}else if(p.x==otherEdge)other=&p;}
            if(!top||!bottom||!other||top->y==bottom->y)continue;
            auto a=*top,b=*bottom;const float du=other->u-top->u;
            a.u=b.u=top->u+(du>0?.5f:du<0?-.5f:0.f);
            std::array<psp_vertex,4> q{a,b,a,b};
            q[0].x=q[1].x=side?edge:-16;q[2].x=q[3].x=side?496:edge;
            emit(PSP_PRIM_TRIANGLE_STRIP,std::span<const psp_vertex>(q));
        }
    };
    if(primitive==PSP_PRIM_SPRITES){
        for(std::size_t i=0;i+1<vertices.size();i+=2){
            std::array<psp_vertex,4> q{vertices[i],vertices[i+1],vertices[i],vertices[i+1]};
            q[2].x=vertices[i+1].x;q[2].u=vertices[i+1].u;q[3].x=vertices[i].x;q[3].u=vertices[i].u;
            for(auto& p:q)p.rgba=vertices[i+1].rgba;
            rectangle(q);
        }
    }else if((primitive==PSP_PRIM_TRIANGLE_STRIP||primitive==PSP_PRIM_TRIANGLE_FAN)&&vertices.size()==4){
        rectangle({vertices[0],vertices[1],vertices[2],vertices[3]});
    }
}
}
