#pragma once
#include <algorithm>
#include <cstdint>
namespace alpha::max_ism {
// The installed MAX shape table at 08A042C8, projected with its native
// floor transform and the settled offsets of the three 128-dot panels.
struct Quad {int ism; int p[8];};
inline constexpr Quad shapes[]={
    {0,{0,-16,96,-16,96,8,0,8}},
    {0,{96,-16,170,-16,170,56,96,8}},
    {0,{0,8,160,112,160,112,0,216}},
    {0,{0,216,96,216,96,240,0,240}},
    {0,{96,216,170,168,170,240,96,240}},
    {0,{170,-16,256,-16,256,112,170,56}},
    {0,{256,-16,341,-16,341,56,256,112}},
    {0,{170,168,256,112,256,240,170,240}},
    {0,{256,112,341,168,341,240,256,240}},
    {0,{341,-16,416,-16,416,8,341,56}},
    {0,{416,-16,512,-16,512,8,416,8}},
    {0,{352,112,352,112,512,8,512,216}},
    {0,{341,168,416,216,416,240,341,240}},
    {0,{416,216,512,216,512,240,416,240}},
    {1,{0,-16,170,-16,170,72,0,72}},
    {1,{0,72,0,72,170,72,0,216}},
    {1,{0,216,170,216,170,240,0,240}},
    {1,{170,152,170,152,170,176,141,176}},
    {1,{122,192,170,192,170,216,94,216}},
    {1,{170,-16,256,-16,256,0,170,72}},
    {1,{256,-16,341,-16,341,72,256,0}},
    {1,{170,152,256,80,256,176,170,176}},
    {1,{256,80,341,152,341,176,256,176}},
    {1,{170,192,341,192,341,240,170,240}},
    {1,{341,-16,512,-16,512,72,341,72}},
    {1,{341,72,341,72,512,72,512,216}},
    {1,{341,152,341,152,370,176,341,176}},
    {1,{341,192,389,192,417,216,341,216}},
    {1,{341,216,512,216,512,240,341,240}},
    {2,{0,-16,170,-16,170,8,0,8}},
    {2,{96,8,96,8,170,8,170,72}},
    {2,{0,8,0,8,170,152,0,152}},
    {2,{0,152,170,152,170,240,0,240}},
    {2,{170,-16,341,-16,341,72,170,72}},
    {2,{170,72,170,72,341,72,256,144}},
    {2,{170,152,256,224,256,240,170,240}},
    {2,{256,224,341,152,341,240,256,240}},
    {2,{341,-16,512,-16,512,8,341,8}},
    {2,{341,8,341,8,416,8,341,72}},
    {2,{512,8,512,8,512,152,341,152}},
    {2,{341,152,512,152,512,240,341,240}}
};
// Native 08A04B98 alpha ramp. Each program has a separate graphic map.
// Read the actual raster, so a frame skip, rematch or rollback does not
// advance a synthetic animation clock.
inline int alpha(unsigned tile,bool arcade) {
    constexpr unsigned h[]={0x6d3f0,0x6d411,0x6d431,0x6d459,0x69090,0x6d4a5,0x6d4cd};
    constexpr unsigned a[]={0x1d95d,0x1d97e,0x1d99e,0x1d9c6,0x16c90,0x1da12,0x1da3a};
    for(int i=0;i<7;++i)if(tile==(arcade?a[i]:h[i]))return 31+i*32;
    return 0;
}
inline void blend(uint32_t *row,int y,unsigned mode,int opacity) {
    // CPS2 P1 style -1,0,1 selects MAX X,A,V geometry.
    int id=mode==255?0:mode==1?2:1;
    constexpr unsigned color[]={0x0000f0,0x00d000,0xd05000};
    bool covered[512]{};
    for(auto &q:shapes){
        if(q.ism!=id)continue;
        int first=512,last=0;
        for(int i=0;i<4;++i){
            int j=(i+1)&3;
            int x0=q.p[2*i],y0=q.p[2*i+1],x1=q.p[2*j],y1=q.p[2*j+1];
            if(y0>y1){std::swap(x0,x1);std::swap(y0,y1);}
            if(y<y0||y>=y1)continue;
            const int dy=y1-y0;
            const int x=(2*dy*x0+(x1-x0)*(2*y+1-2*y0)+dy-1)/(2*dy);
            first=std::min(first,x);last=std::max(last,x);
        }
        for(int x=first;x<last;++x)covered[x]=true;
    }
    for(int x=0;x<512;++x)if(covered[x]){
        unsigned result=0;
        for(int n=0;n<=16;n+=8)
            result|=((((row[x]>>n)&255u)*(255-opacity)+((color[id]>>n)&255u)*opacity+127)/255)<<n;
        row[x]=result;
    }
}
}
