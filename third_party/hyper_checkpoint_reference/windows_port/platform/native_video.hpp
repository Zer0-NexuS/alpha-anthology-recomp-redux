#pragma once
#ifdef UPPER_PVR
#include "pvr_tiles.hpp"
#endif
class UpperVideo {
    Memory& m;
    std::array<bool,2> bison_preview{};
    std::array<bool,32> bison_palette_ready{};
    std::array<std::array<uint16_t,16>,32> bison_palettes{};
#ifdef UPPER_PVR
    std::array<uint32_t,32> bison_palette_hashes{};
#endif
    std::array<bool,128> palette_ready{};
#ifdef UPPER_PVR
    PvrTiles gpu;
    std::array<uint32_t,128> palette_hashes{};
#endif
    struct Tile{uint64_t key=~uint64_t(0);bool empty=true;std::array<uint8_t,512> data;};
    std::unique_ptr<Tile[]> tiles{new Tile[2048]};
    std::array<uint16_t,2048> colors{};std::array<bool,2048> valid{};
    uint32_t context=0,palette=0;uint64_t generation=~uint64_t(0);
    std::array<uint32_t,8> bank_bases{},bank_kinds{};
    uint16_t u16(uint32_t a){return readmem<uint16_t>(&m,a);}uint32_t u32(uint32_t a){return readmem<uint32_t>(&m,a);}
    const uint8_t* tile(unsigned bank,unsigned code,unsigned size){
        uint32_t base=bank_bases[bank],kind=bank_kinds[bank];uint64_t key=(uint64_t(base)<<32)|(code<<8)|size;
        auto& cached=tiles[((base>>11)^code^(size<<4))&2047];if(cached.key==key)return cached.empty?nullptr:cached.data.data();auto* out=cached.data.data();unsigned bytes=size*size/2;
        if(kind<3)m.ram.read(base+code*bytes,out,bytes);else{
        unsigned offset=size==8?0:size==16?16:32;uint32_t first=u32(base+offset)*4,count=u32(base+offset+4),table=u32(base+offset+8);
        uint32_t entry=code>=first&&code-first<count?u32(base+table+(code-first)*4):0;
        if(!entry)std::memset(out,255,bytes);else{uint32_t at=base+(entry&0xffffff);if(!(entry&0x80000000))m.ram.read(at,out,bytes);else{unsigned written=0;while(written<bytes){unsigned flags=readmem<uint8_t>(&m,at++);for(unsigned mask=128;mask&&written<bytes;mask>>=1){unsigned value=readmem<uint8_t>(&m,at++);if(!(flags&mask)){out[written++]=value;continue;}unsigned distance=(value>>4)+1,length=(value&15)+2;if(distance>written||written+length>bytes)throw std::runtime_error("graphics_tile");while(length--){out[written]=out[written-distance];++written;}}}}}
        }
        cached.empty=std::all_of(out,out+bytes,[](uint8_t b){return b==255;});cached.key=key;return cached.empty?nullptr:out;
    }
    uint16_t color(unsigned index){if(index>=colors.size())throw std::runtime_error("palette_index");if(valid[index])return colors[index];unsigned c=u16(palette+index*2),bright=16+(c>>12);auto component=[&](unsigned shift){return std::max(0,int(((c>>shift)&15)*bright*255/465)-15);};valid[index]=true;return colors[index]=((component(8)>>3)<<11)|((component(4)>>2)<<5)|(component(0)>>3);}
    uint16_t bison_uniform(unsigned pal,unsigned pen,uint16_t pixel){
        // These are the costume ramps in the game's P1/P2 Bison portrait and
        // standing-sprite palettes. In particular, the warm highlight at pen
        // 1 of palettes 0/3 (P1) or 4/7 (P2) is cloth. The yellow entries
        // at pen 11-14 of palettes 3/7 are separate art; a hue test alone
        // mistakes them for cloth or misses the warm red highlight.
        bool cloth=( (pal==0||pal==3||pal==4||pal==7) && pen>=1 && pen<=6 ) ||
                   ( (pal==2||pal==6) && pen>=10 && pen<=14 ) ||
                   ( (pal==8||pal==9) && pen>=1 && pen<=5 );
        if(!cloth)return pixel;
        unsigned r=(pixel>>11)&31,g=(pixel>>5)&63,b=pixel&31;
        return uint16_t(((r*8/32)<<11)|((g*4/5)<<5)|std::min(31u,b+r*23/32));
    }
    void draw(int x,int y,unsigned size,unsigned bank,unsigned code,unsigned pal,bool flipx,bool flipy,int clip_top=0,int clip_bottom=224,bool bison=false){
        if(x>=384||y>=clip_bottom||x+int(size)<=0||y+int(size)<=clip_top)return;auto* data=tile(bank,code,size);if(!data)return;
        if(bison&&!bison_palette_ready[pal]){
            for(unsigned i=0;i<15;++i)bison_palettes[pal][i]=bison_uniform(pal,i,color(pal*16+i));
#ifdef UPPER_PVR
            uint32_t hash=2166136261u;
            for(unsigned i=0;i<15;++i)hash=(hash^bison_palettes[pal][i])*16777619u;
            bison_palette_hashes[pal]=hash;
#endif
            bison_palette_ready[pal]=true;
        }
#ifdef UPPER_PVR
        if(!palette_ready[pal]){uint32_t hash=2166136261u;for(unsigned i=0;i<15;++i)hash=(hash^color(pal*16+i))*16777619u;palette_hashes[pal]=hash;palette_ready[pal]=true;}
        uint32_t hash=bison?bison_palette_hashes[pal]:palette_hashes[pal];
        uint64_t key=(uint64_t(bank_bases[bank])<<32)|(uint64_t(code)<<16)|(pal<<6)|size;
        gpu.draw(x,y,size,key,data,bison?bison_palettes[pal].data():colors.data()+pal*16,hash,pal,flipx,flipy,clip_top,clip_bottom);
#else
        if(!palette_ready[pal]){for(unsigned i=0;i<15;++i)color(pal*16+i);palette_ready[pal]=true;}const uint16_t* tile_colors=colors.data()+pal*16;
        if(bison)tile_colors=bison_palettes[pal].data();
        for(int yy=std::max(0,clip_top-y);yy<std::min(int(size),clip_bottom-y);++yy){int sy=flipy?size-1-yy:yy;for(int xx=std::max(0,-x);xx<std::min(int(size),384-x);++xx){int sx=flipx?size-1-xx:xx;unsigned at=sy*size+sx,pen=(data[at/2]>>(4*(at&1)))&15;if(pen!=15){unsigned at_frame=(y+yy)*384+x+xx;frame[at_frame]=tile_colors[pen];
#ifdef HYPER_OWNER_TRACE
          debug_owner[at_frame]=(bank<<28)|(pal<<20)|(code<<4)|pen;
#endif
        }}}
#endif
    }
    void layer(unsigned n){unsigned size=1<<(n+2),mask=64*size-1,base=u32(0xbe2100+n*4);unsigned sx=u16(0xbe2118+(n-1)*4)+64,sy=u16(0xbe211a+(n-1)*4)+16;
        if(n==2&&(u16(0xbe212e)&1)){
            unsigned rows=u32(0xbe2110)&~2047u,offset=u16(0xbe212c);
            for(int top=0;top<224;){
                unsigned shift=u16(rows+(((top+16+offset)&1023)*2))&511,bottom=top+1;
                while(bottom<224&&(u16(rows+(((bottom+16+offset)&1023)*2))&511)==shift)++bottom;
                unsigned scroll=sx+shift;
                for(int y=top-int((sy+top)%size);y<int(bottom);y+=size){unsigned row=((sy+y)&mask)/size;
                    for(int x=-int(scroll%size);x<384;x+=size){unsigned col=((scroll+x)&mask)/size,off=(row&15)+col*16+((row&~15u)<<6);unsigned code=u16(base+off*4),attr=u16(base+off*4+2);draw(x,y,size,1,code,64+(attr&31),attr&32,attr&64,top,bottom);}}
                top=bottom;
            }return;
        }
        for(int y=-int(sy%size);y<224;y+=size){unsigned row=((sy+y)&mask)/size;for(int x=-int(sx%size);x<384;x+=size){unsigned col=((sx+x)&mask)/size,low=32>>(n-1);unsigned offset=(row&(low-1))+col*low+((row&~(low-1))<<6);unsigned code=u16(base+offset*4),attr=u16(base+offset*4+2);draw(x,y,size,n==3?5:1,code,n*32+(attr&31),attr&32,attr&64);}}
    }
    struct Object{uint16_t x,y,code,attr;};std::array<Object,900> objects;unsigned object_count=0;
    void sprites(unsigned priority){for(unsigned at=0;at<object_count;++at){unsigned i=priority==7?at:object_count-1-at;auto o=objects[i];if(!o.code||(o.x>>13)!=priority)continue;unsigned bank=(o.y>>13)&7,nx=1+((o.attr>>8)&15),ny=1+((o.attr>>12)&15);int x=((o.x&1023)-u16(0xbe218a))&1023,y=((o.y&1023)-u16(0xbe218c))&1023;if(x>=512)x-=1024;if(y>=512)y-=1024;
        unsigned pal=o.attr&31;
        bool bison=(bison_preview[0]&&((bank==1&&pal<4)||(bank==0&&pal==8)))||
                   (bison_preview[1]&&((bank==1&&pal>=4&&pal<8)||(bank==0&&pal==9)));
        for(unsigned yy=0;yy<ny;++yy)for(unsigned xx=0;xx<nx;++xx){unsigned dx=o.attr&32?nx-1-xx:xx,dy=o.attr&64?ny-1-yy:yy;unsigned code=(o.code&~15u)+((o.code+xx)&15)+yy*16;draw(x+dx*16,y+dy*16,16,bank,code,pal,o.attr&32,o.attr&64,0,224,bison);}}}
public:
    std::array<uint16_t,384*224> frame{};explicit UpperVideo(Memory& memory):m(memory){}
#ifdef HYPER_OWNER_TRACE
    std::array<uint32_t,384*224> debug_owner{};
#endif
    void set_bison_preview(bool p1,bool p2){bison_preview={p1,p2};}
    void render(uint64_t asset_generation){if(generation!=asset_generation){for(unsigned i=0;i<2048;++i)tiles[i].key=~uint64_t(0);generation=asset_generation;
#ifdef UPPER_PVR
        gpu.invalidate();
#endif
    }context=u32(0x1dc078);palette=u32(0xbe2114);
    for(unsigned b=0;b<8;++b){bank_bases[b]=u32(context+0x30+b*4);bank_kinds[b]=u32(context+0x50+b*4);}
#ifndef UPPER_PVR
    frame.fill(0);
#ifdef HYPER_OWNER_TRACE
    debug_owner.fill(0);
#endif
#endif
    valid.fill(false);palette_ready.fill(false);bison_palette_ready.fill(false);uint32_t base=u32(0xbe2180);if(!(readmem<uint8_t>(&m,0xbe21a0)&1))base+=0x2000;object_count=0;
#ifdef UPPER_PVR
        gpu.begin();
#endif
        for(;object_count<objects.size();++object_count){auto& o=objects[object_count];m.ram.read(base+object_count*8,&o,sizeof(o));if(o.x==0x8000&&o.y==0x8000)break;}
        unsigned control=u16(0xbe2146),pc=u16(0xbe2186);unsigned order[4],priority[4]={0,(pc>>4)&7,(pc>>8)&7,(pc>>12)&7};for(unsigned i=0;i<4;++i)order[i]=(control>>(6+2*i))&3;unsigned previous=8;for(int i=3;i>=0;--i)if(order[i]){priority[order[i]]=std::min(previous,priority[order[i]]);previous=priority[order[i]];}
        for(unsigned p=0;p<8;++p){sprites(p);for(unsigned i=0;i<4;++i)if(order[i]&&priority[order[i]]==p&&(control&(1<<order[i])))layer(order[i]);}
#ifdef UPPER_PVR
        gpu.end();
#endif
    }
};
