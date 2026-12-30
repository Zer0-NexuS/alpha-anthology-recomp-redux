#pragma once
#include "mix_media.h"
#include "mix_reveal.h"
#include "../third_party/RecompHostKit/include/recomp_hostkit/overlay_sdl.hpp"
#include <SDL3/SDL.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <string_view>
#include <stdexcept>
#include <vector>

namespace alpha {
struct CollectionCard {const char *id,*title,*art;unsigned module;bool playable;};
inline constexpr std::array collectionCards{
    CollectionCard{"publicity","STREET FIGHTER ALPHA: WARRIORS' DREAMS (Capcom Power System Changer)","publicity",0,true},
    CollectionCard{"alpha","STREET FIGHTER ALPHA","alpha",206,true},
    CollectionCard{"alpha2","STREET FIGHTER ALPHA 2","alpha2",543,true},
    CollectionCard{"zero2alpha","STREET FIGHTER ZERO 2 ALPHA","zero2alpha",348,true},
    CollectionCard{"alpha2gold","STREET FIGHTER ALPHA 2 GOLD","alpha2gold",526,true},
    CollectionCard{"alpha3","STREET FIGHTER ALPHA 3","alpha3",253,true},
    CollectionCard{"upper","STREET FIGHTER ALPHA 3 UPPER","upper",350,true},
    CollectionCard{"max","STREET FIGHTER ALPHA 3 MAX","max",0,true},
    CollectionCard{"hyper","HYPER STREET FIGHTER ALPHA","hyper",544,true},
    CollectionCard{"hyper-max","HYPER STREET FIGHTER ALPHA MAX","hyper-max",0,true},
    CollectionCard{"gemfighter","SUPER GEM FIGHTER MINI MIX","gemfighter",536,true},
    CollectionCard{"gbc-alpha","STREET FIGHTER ALPHA - GAME BOY COLOR","gbc-alpha",0,true},
    CollectionCard{"gba-alpha3","STREET FIGHTER ALPHA 3 - GAME BOY ADVANCE","gba-alpha3",0,true},
    CollectionCard{"snes-alpha2","STREET FIGHTER ALPHA 2 - SUPER NINTENDO","snes-alpha2",0,true},
    CollectionCard{"saturn-zero3","STREET FIGHTER ZERO 3 - SEGA SATURN","saturn-zero3",0,true}
};
inline constexpr unsigned alpha3CardIndex=5;
inline constexpr CollectionCard mixCard{"sfz3mix","STREET FIGHTER ZERO 3 MIX","sfz3mix",0,true};
inline constexpr unsigned menuSettings=collectionCards.size(),menuQuit=menuSettings+1,
    menuTraining=menuSettings+2,menuControllers=menuSettings+3,menuStart=menuSettings+4,menuStartup=menuSettings+5;
inline constexpr std::array<unsigned,6> menuActions{menuTraining,menuSettings,menuControllers,menuStartup,menuStart,menuQuit};

struct CarouselFooterAction { unsigned id; std::string_view name; float center, width; };
inline constexpr std::array carouselFooter{
    CarouselFooterAction{menuTraining,"Training",-471,165},
    CarouselFooterAction{menuSettings,"Game Settings",-223,240},
    CarouselFooterAction{menuControllers,"Controller Settings",113,330},
    CarouselFooterAction{menuStartup,"Startup",420,150},
    CarouselFooterAction{menuStart,"Start Game",688,220}
};

class AnthologyCarousel {
    SDL_Renderer *renderer;
    static constexpr unsigned hyperMaxTitleCard = 32;
    static constexpr unsigned mixTitleCard = hyperMaxTitleCard + 1;
    std::array<SDL_Texture*,mixTitleCard+1> textures{};
    std::array<SDL_FRect,mixTitleCard+1> content{};
    MixReveal mixReveal;
    std::array<std::string,3> saturnDescription;
    unsigned lastCard=alpha3CardIndex;
    double position=alpha3CardIndex;
    bool positioned=false;
    struct LogoPlace{unsigned card;float x,y,w,h,depth;};
    std::array<LogoPlace,collectionCards.size()> logoPlaces(float cx,float top)const{
        std::array<LogoPlace,collectionCards.size()> out{};
        const double count=collectionCards.size();
        for(unsigned i=0;i<out.size();++i){
            double d=double(i)-position;while(d>count/2)d-=count;while(d<-count/2)d+=count;
            const float angle=float(d*6.283185307179586/count),front=(1+std::cos(angle))*.5f;
            const auto &source=content[logoIndex(i)];
            const float depth=.47f+.53f*front*front*front;
            // Every title has the same visible height at the same depth.
            // A single scalar preserves the supplied image's aspect ratio.
            const float fit=180.f/source.h*depth;
            const float w=source.w*fit,h=source.h*fit;
            out[i]={i,cx+690*std::sin(angle)-w/2,top+345+176*std::cos(angle)-h/2,w,h,front};
        }
        std::sort(out.begin(),out.end(),[](auto a,auto b){return a.depth<b.depth;});return out;
    }
    unsigned logoIndex(unsigned card) const {
        if(card==alpha3CardIndex&&mixReveal.mixFace())return mixTitleCard;
        constexpr std::array<unsigned,collectionCards.size()> indices{31,22,23,15,24,25,9,13,11,hyperMaxTitleCard,26,16,17,27,29};return indices[card];
    }
    void vertical(float x,float y,float w,float h,float factor,Uint32 upper,Uint32 lower){
        auto color=[](Uint32 c){return SDL_FColor{float((c>>16)&255)/255,float((c>>8)&255)/255,float(c&255)/255,float(c>>24)/255};};
        const SDL_Vertex vertices[4]={{{x*factor,y*factor},color(upper),{}},{{(x+w)*factor,y*factor},color(upper),{}},{{(x+w)*factor,(y+h)*factor},color(lower),{}},{{x*factor,(y+h)*factor},color(lower),{}}};
        constexpr int indices[6]{0,1,2,0,2,3};SDL_SetRenderDrawBlendMode(renderer,SDL_BLENDMODE_BLEND);SDL_RenderGeometry(renderer,nullptr,vertices,4,indices,6);
    }
    void outline(float x,float y,float w,float h,float cut,float factor,Uint32 color){
        SDL_SetRenderDrawBlendMode(renderer,SDL_BLENDMODE_BLEND);SDL_SetRenderDrawColor(renderer,Uint8(color>>16),Uint8(color>>8),Uint8(color),Uint8(color>>24));
        const SDL_FPoint points[9]={{(x+cut)*factor,y*factor},{(x+w-cut)*factor,y*factor},{(x+w)*factor,(y+cut)*factor},{(x+w)*factor,(y+h-cut)*factor},{(x+w-cut)*factor,(y+h)*factor},{(x+cut)*factor,(y+h)*factor},{x*factor,(y+h-cut)*factor},{x*factor,(y+cut)*factor},{(x+cut)*factor,y*factor}};
        SDL_RenderLines(renderer,points,9);
    }
    void label(rhk::ui::SdlOverlay &p,std::string_view text,float x,float y,Uint32 color,float maximum=10000,bool center=false){
        const float width=p.text_width(text,true),fit=std::min(1.f,maximum/std::max(1.f,width));
        if(center)x-=width*fit/2;
        float sx=1,sy=1;SDL_GetRenderScale(renderer,&sx,&sy);SDL_SetRenderScale(renderer,sx*fit,sy*fit);
        p.text(text,x/fit+1,y/fit+2,Uint32(color&0xff000000u),true);p.text(text,x/fit,y/fit,color,true);SDL_SetRenderScale(renderer,sx,sy);
    }
    static std::vector<std::string> wrap(rhk::ui::SdlOverlay& p,std::string_view text,float width,float scale){
        std::vector<std::string> lines;std::string line;
        while(!text.empty()){
            auto end=text.find(' ');auto word=text.substr(0,end);auto next=line.empty()?std::string(word):line+" "+std::string(word);
            if(!line.empty()&&p.text_width(next,true)*scale>width){lines.push_back(std::move(line));line=std::string(word);}else line=std::move(next);
            if(end==std::string_view::npos)break;text.remove_prefix(end+1);
        }
        if(!line.empty())lines.push_back(std::move(line));return lines;
    }
    float paragraph(rhk::ui::SdlOverlay& p,const std::vector<std::string>& lines,float x,float y,float scale,float spacing,unsigned boldPrefix=0){
        float sx=1,sy=1;SDL_GetRenderScale(renderer,&sx,&sy);SDL_SetRenderScale(renderer,sx*scale,sy*scale);
        for(const auto& line:lines){
            p.text(line,x/scale+1,y/scale+2,0xff000000,true);p.text(line,x/scale,y/scale,0xffeeeaf7,true);
            if(boldPrefix){auto bold=line.substr(0,std::min<std::size_t>(line.size(),boldPrefix));p.text(bold,x/scale+.6f,y/scale,0xffffffff,true);boldPrefix=boldPrefix>line.size()+1?boldPrefix-unsigned(line.size()+1):0;}
            y+=spacing;
        }
        SDL_SetRenderScale(renderer,sx,sy);return y;
    }
    void backdrop(rhk::ui::SdlOverlay &p,float factor,float cx,float top,std::string_view title,Uint32 titleColor=0xff0d0b0b){
        const auto extent=p.extent();float sw=0,sh=0;SDL_GetTextureSize(textures[20],&sw,&sh);
        const float fit=std::max(extent.w/sw,extent.h/sh),w=sw*fit,h=sh*fit;
        picture(textures[20],(extent.w-w)/2,(extent.h-h)/2,w,h,factor);
        p.rect(0,0,extent.w,extent.h,0x64070a16);
        p.rect(cx-876,top+38,1752,906,0x98090f20);
        outline(cx-880,top+32,1760,918,9,factor,0xff1a2453);
        outline(cx-877,top+35,1754,912,8,factor,0xffffab38);
        outline(cx-874,top+38,1748,906,7,factor,0xffa64b0e);
        vertical(cx-862,top+52,1724,68,factor,0xfff7a03c,0xffbc4d0c);
        p.rect(cx-862,top+52,1724,2,0xffffd28a);p.rect(cx-862,top+118,1724,2,0xfff9a638);
        // Clean swept accents echo the reference's orange header endcaps.
        for(unsigned i=0;i<3;++i){float inset=24+i*21;outline(cx+748-inset,top+61+i*5,104,46-i*10,18-i*4,factor,0x50ffe9ad);}
        if(auto logo=p.brand_size()){float scale=std::min(155.f/logo->w,62.f/logo->h);p.brand(cx-826,top+55,logo->w*scale,logo->h*scale,255);}
        label(p,title,cx,top+69,titleColor,800,true);
    }
    static uint32_t word(const unsigned char *p){return uint32_t(p[0])|(uint32_t(p[1])<<8)|(uint32_t(p[2])<<16)|(uint32_t(p[3])<<24);}
    SDL_Texture *load(const std::filesystem::path &path,SDL_FRect &bounds){
        std::ifstream f(path,std::ios::binary|std::ios::ate);
        if(!f||f.tellg()<16||f.tellg()>64*1024*1024)throw std::runtime_error("Missing or invalid Anthology menu asset: "+path.filename().string());
        std::vector<unsigned char> b(size_t(f.tellg()));f.seekg(0);f.read(reinterpret_cast<char*>(b.data()),b.size());
        if(!f||std::string_view(reinterpret_cast<char*>(b.data()),8)!=std::string_view("AAMENU1\0",8))throw std::runtime_error("Invalid Anthology menu asset header");
        auto w=word(b.data()+8),h=word(b.data()+12);
        if(!w||!h||w>4096||h>4096||b.size()!=16+size_t(w)*h*4)throw std::runtime_error("Invalid Anthology menu asset dimensions");
        unsigned left=w,top=h,right=0,bottom=0;
        for(unsigned y=0;y<h;++y)for(unsigned x=0;x<w;++x)if(b[16+(size_t(y)*w+x)*4+3]){left=std::min(left,x);top=std::min(top,y);right=std::max(right,x+1);bottom=std::max(bottom,y+1);}
        if(right<=left||bottom<=top)throw std::runtime_error("Empty menu artwork");
        bounds={float(left),float(top),float(right-left),float(bottom-top)};
        auto t=SDL_CreateTexture(renderer,SDL_PIXELFORMAT_RGBA32,SDL_TEXTUREACCESS_STATIC,int(w),int(h));
        if(!t||!SDL_UpdateTexture(t,nullptr,b.data()+16,int(w)*4)){SDL_DestroyTexture(t);throw std::runtime_error(SDL_GetError());}
        SDL_SetTextureBlendMode(t,SDL_BLENDMODE_BLEND);SDL_SetTextureScaleMode(t,SDL_SCALEMODE_LINEAR);return t;
    }
    SDL_Texture *cover(unsigned card)const{
        std::string_view art=collectionCards[card].art;
        unsigned index=art=="alpha"?3:art=="alpha2"?4:art=="alpha2gold"?5:art=="gemfighter"?7:6;
        return textures[index];
    }
    void picture(SDL_Texture *t,float x,float y,float w,float h,float factor,Uint8 shade=255,const SDL_FRect *source=nullptr){
        SDL_SetTextureColorMod(t,shade,shade,shade);SDL_FRect d{x*factor,y*factor,w*factor,h*factor};
        SDL_RenderTexture(renderer,t,source,&d);SDL_SetTextureColorMod(t,255,255,255);
    }
    void composedCover(rhk::ui::SdlOverlay &p,unsigned art,float x,float y,float scale,float factor,Uint8 shade){
        // Original Anthology card geometry: white 277x351 frame, artwork near
        // the top, logo overlapping its lower edge, common bottom padding.
        p.rect(x,y,277*scale,351*scale,0xff000000u|uint32_t(shade)*0x010101u);
        float sw=0,sh=0;SDL_GetTextureSize(textures[art],&sw,&sh);
        const float square=std::min(sw,sh),verticalFocus=art==12?.25f:art==10?0.f:.5f;
        SDL_FRect crop{(sw-square)/2,(sh-square)*verticalFocus,square,square};
        // Match the decoded original Alpha 3 cover: 14 source pixels of white
        // at both sides (249-pixel art panel), rather than the old 8-pixel inset.
        if(art==8){
            // Upper's supplied transparent portrait sits on a clean black
            // panel, aligned with the original card's 14-pixel side inset.
            // The approved lower boundary is E. Honda's belly at source
            // y=1506. Keep the original aspect ratio and a two-pixel black
            // outline; the supplied source artwork stays unchanged.
            p.rect(x+14*scale,y+13*scale,249*scale,249*scale,0xff000000);
            auto poster=content[art];poster.h=std::min(poster.h,1506.f-poster.y);
            const float fit=245.f/std::max(poster.w,poster.h);
            const float pw=poster.w*fit,ph=poster.h*fit;
            picture(textures[art],x+(14+(249-pw)/2)*scale,y+(13+(249-ph)/2)*scale,pw*scale,ph*scale,factor,shade,&poster);
        }else picture(textures[art],x+14*scale,y+13*scale,249*scale,249*scale,factor,shade,&crop);
        const auto &logo=content[art+1];float size=std::min(249.f/logo.w,140.f/logo.h)*scale;
        const float w=logo.w*size,h=logo.h*size;
        picture(textures[art+1],x+(277*scale-w)/2,y+343*scale-h,w,h,factor,shade,&logo);
    }
    void handheldCover(rhk::ui::SdlOverlay &p,unsigned art,float x,float y,float scale,float factor,Uint8 shade){
        // Preserve the supplied complete box cover at its own aspect ratio.
        // Use the same 277x351 frame and 249x249 panel as the approved cards.
        p.rect(x,y,277*scale,351*scale,0xff000000u|uint32_t(shade)*0x010101u);
        const auto &source=content[art];float fit=249.f/std::max(source.w,source.h);
        float w=source.w*fit,h=source.h*fit;
        picture(textures[art],x+(14+(249-w)/2)*scale,y+(13+(249-h)/2)*scale,w*scale,h*scale,factor,shade,&source);
        auto line=[&](std::string_view text,float row){
            float width=p.text_width(text,true);
            p.text(text,x+(277*scale-width)/2,y+row*scale,0xff000000,true);
        };
        line("GAME BOY",278);
        line(art==16?"COLOR":"ADVANCE",305);
    }
public:
    AnthologyCarousel(SDL_Renderer *r,const std::filesystem::path &folder,bool mixInstalled=false):renderer(r){
        content[hyperMaxTitleCard]={0,0,356,180};
        constexpr std::array names{"heading","left","right","alpha","alpha2","alpha2gold","alpha3","gemfighter","upper-art","upper-logo","hyper-art","hyper-logo","max-art","max-logo","zero2alpha-art","zero2alpha-logo","gbc-alpha-art","gba-alpha3-art","upper-ps2-disc","upper-naomi-disc","menu-background","menu-spotlight","alpha-logo","alpha2-logo","alpha2gold-logo","alpha3-logo","gemfighter-logo","snes-alpha2-art","saturn-zero3-disc","saturn-zero3-cover","upper-dreamcast-disc","publicity-cartridge"};
        try{
            for(unsigned i=0;i<names.size();++i)textures[i]=load(folder/(std::string(names[i])+".rgba"),content[i]);
            const auto hyperMaxLogo=folder/"hyper-max-logo.rgba";
            try {
                textures[hyperMaxTitleCard]=load(hyperMaxLogo,content[hyperMaxTitleCard]);
            } catch(const std::exception &error) {
                SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION,"%s",error.what());
            }
            if(mixInstalled){
                try {
                    textures[mixTitleCard]=load(folder/"sfz3mix-logo.rgba",content[mixTitleCard]);
                    SDL_SetTextureScaleMode(textures[mixTitleCard],SDL_SCALEMODE_NEAREST);
                } catch(const std::exception &error) {
                    SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION,"%s",error.what());
                }
            }
            std::ifstream file(folder/"saturn-description.txt",std::ios::binary);if(!file)throw std::runtime_error("Missing Saturn description");
            std::string text((std::istreambuf_iterator<char>(file)),{});if(text.size()>4096)throw std::runtime_error("Saturn description exceeds its limit");
            for(unsigned i=0;i<3;++i){auto end=text.find("\n\n");saturnDescription[i]=text.substr(0,end);while(!saturnDescription[i].empty()&&(saturnDescription[i].back()=='\n'||saturnDescription[i].back()=='\r'))saturnDescription[i].pop_back();if(i<2){if(end==std::string::npos)throw std::runtime_error("Incomplete Saturn description");text.erase(0,end+2);}}
            // The retained font atlas uses ASCII apostrophes. Keep the source
            // UTF-8 copy unchanged and render its typographic apostrophes with
            // the matching supported glyph rather than three question marks.
            for(auto& value:saturnDescription)for(std::size_t at=0;(at=value.find("\xe2\x80\x99",at))!=std::string::npos;)value.replace(at,3,"'");
        }
        catch(...){for(auto t:textures)SDL_DestroyTexture(t);throw;}
    }
    ~AnthologyCarousel(){for(auto t:textures)SDL_DestroyTexture(t);}
    AnthologyCarousel(const AnthologyCarousel&)=delete;
    bool mixSelected() const { return mixReveal.mixSelected(); }
    bool mixFlipping() const { return mixReveal.flipping(); }
    bool mixAvailable() const { return textures[mixTitleCard]!=nullptr; }
    void cancelMixTaps() { mixReveal.cancelTaps(); }
    void mixStart(uint64_t source,uint64_t now) {
        if (mixAvailable()) mixReveal.startTap(source,now);
    }
    void update(double dt,unsigned selection){
        mixReveal.update(dt);
        if(selection!=alpha3CardIndex)cancelMixTaps();
        if(selection>=collectionCards.size())return;
        if(!positioned){lastCard=selection;position=selection;positioned=true;return;}
        lastCard=selection;double delta=double(selection)-position;
        const double count=collectionCards.size();while(delta>count/2)delta-=count;while(delta<-count/2)delta+=count;
        position+=delta*std::min(1.,std::max(0.,dt)*14.);
        while(position<0)position+=count;while(position>=count)position-=count;
    }
    unsigned selectedCard()const{return lastCard;}
    void drawUpperVersions(rhk::ui::SdlOverlay &overlay,unsigned selection,std::string_view notice,bool naomiAvailable=false,bool dreamcastAvailable=false){
        overlay.canvas([&](rhk::ui::SdlOverlay &p){
            auto extent=p.extent();int outputW=0,outputH=0;SDL_GetRenderOutputSize(renderer,&outputW,&outputH);
            const float factor=outputW/extent.w,cx=extent.w/2,top=(extent.h-1080)/2;
            backdrop(p,factor,cx,top,"Select Version");
            label(p,"Street Fighter Alpha 3 Upper",cx,top+153,0xffffffff,1100,true);
            constexpr std::array<unsigned,3> discs{18,19,30};
            constexpr std::array<std::string_view,3> platforms{"PlayStation 2","NAOMI GD-ROM","Dreamcast"};
            for(unsigned i=0;i<discs.size();++i){
                const bool available=i==0||(i==1&&naomiAvailable)||(i==2&&dreamcastAvailable);
                const float center=cx+(int(i)-1)*560;const auto &source=content[discs[i]];
                p.rect(center-255,top+226,510,645,selection==i?0x60575080:0x40080d20);
                outline(center-255,top+226,510,645,9,factor,selection==i?0xffffba4b:0x706e708d);
                const float fit=400.f/std::max(source.w,source.h),w=source.w*fit,h=source.h*fit;
                picture(textures[discs[i]],center-w/2,top+493-h/2,w,h,factor,available?255:175,&source);
                label(p,platforms[i],center,top+739,available?0xffffffff:0xffc3bdd0,470,true);
                label(p,i==2?"Zero 3 for Matching Service":i==1?"Zero 3 Upper":"Alpha Anthology",center,top+785,0xffeeeaf7,470,true);
                label(p,available?"Ready to Play":"Connection planned",center,top+829,available?0xffedbd70:0xffc3bdd0,470,true);
            }
            if(!notice.empty())label(p,notice,cx,top+899,0xffffc878,1600,true);
            p.rect(0,top+962,extent.w,65,0xdf302d50);p.rect(0,top+962,extent.w,2,0xffc2bbdc);
            label(p,"LEFT / RIGHT  Select version     ENTER / A  Confirm     ESC / B  Back",cx,top+980,0xffffffff,1700,true);
        });
    }
    int upperVersionHit(float x,float y,float width,float height)const{
        const float scale=std::min(width/1920.f,height/1080.f),cx=width/(2*scale),top=(height/scale-1080)/2;
        x/=scale;y=y/scale-top;
        if(y<226||y>871)return -1;
        for(int i=0;i<3;++i){float center=cx+(i-1)*560;if(x>=center-255&&x<=center+255)return i;}
        return -1;
    }
    void drawSaturnDisc(rhk::ui::SdlOverlay &overlay,unsigned selection,std::string_view notice,bool english){
        overlay.canvas([&](rhk::ui::SdlOverlay &p){
            const auto extent=p.extent();int outputW=0,outputH=0;SDL_GetRenderOutputSize(renderer,&outputW,&outputH);
            const float factor=outputW/extent.w,cx=extent.w/2,top=(extent.h-1080)/2;
            backdrop(p,factor,cx,top,"Sega Saturn");
            label(p,"Street Fighter Zero 3",cx,top+154,0xffffffff,1300,true);
            const float center=cx-390;const auto &source=content[28];
            outline(center-285,top+245,570,625,10,factor,selection==0?0xffffba4b:0x706e708d);
            const float fit=500.f/std::max(source.w,source.h),w=source.w*fit,h=source.h*fit;
            picture(textures[28],center-w/2,top+514-h/2,w,h,factor,255,&source);
            label(p,"START GAME",center,top+801,selection==0?0xffffc44b:0xffffffff,490,true);
            const float x=cx+15;
            label(p,saturnDescription[0],x,top+264,0xffffc44b,735);
            float bodyScale=.72f,spacing=bodyScale*42.f;auto first=wrap(p,saturnDescription[1],735,bodyScale),second=wrap(p,saturnDescription[2],735,bodyScale);
            while((first.size()+second.size())*spacing+20>435&&bodyScale>.5f){bodyScale-=.02f;spacing=bodyScale*42.f;first=wrap(p,saturnDescription[1],735,bodyScale);second=wrap(p,saturnDescription[2],735,bodyScale);}
            float end=paragraph(p,first,x,top+320,bodyScale,spacing,unsigned(std::string_view("This port of Street Fighter Zero 3 is beloved by many fans").size()));
            paragraph(p,second,x,end+20,bodyScale,spacing);
            p.rect(x-18,top+785,768,85,selection==1?0x70575080:0x40080d20);
            outline(x-18,top+785,768,85,8,factor,selection==1?0xffffba4b:0x706e708d);
            label(p,"LANGUAGE",x,top+811,0xffffffff,310);
            label(p,english?"< English >":"< Japanese >",x+325,top+811,0xffffc44b,400);
            if(!notice.empty())label(p,notice,cx,top+900,0xffffc878,1600,true);
            p.rect(0,top+962,extent.w,65,0xdf302d50);p.rect(0,top+962,extent.w,2,0xffc2bbdc);
            label(p,"UP / DOWN  Disc or language     ENTER / A  Select     ESC / B  Back",cx,top+980,0xffffffff,1700,true);
        });
    }
    int saturnDiscHit(float x,float y,float width,float height)const{
        const float scale=std::min(width/1920.f,height/1080.f),cx=width/(2*scale),top=(height/scale-1080)/2;
        x/=scale;y=y/scale-top;
        if(x>=cx-675&&x<=cx-105&&y>=245&&y<=870)return 0;
        if(x>=cx-3&&x<=cx+765&&y>=785&&y<=870)return 1;
        return -1;
    }
    void draw(rhk::ui::SdlOverlay &overlay,unsigned selection,std::string_view notice,bool maxInstalled=false,bool gbaInstalled=false,bool gbcInstalled=false,bool snesInstalled=false,bool saturnInstalled=false,bool saturnEnglish=true,bool hyperMaxInstalled=false){
        if(selection<collectionCards.size())lastCard=selection;
        overlay.canvas([&](rhk::ui::SdlOverlay &p){
            const auto extent=p.extent();int outputW=0,outputH=0;SDL_GetRenderOutputSize(renderer,&outputW,&outputH);
            const float factor=outputW/extent.w,cx=extent.w/2,top=(extent.h-1080)/2;
            backdrop(p,factor,cx,top,"Select Game",0xffffffff);
            const auto &card=lastCard==alpha3CardIndex&&mixReveal.mixFace()?mixCard:collectionCards[lastCard];
            const std::string_view key=card.id;
            const bool installed=key=="max"?maxInstalled:key=="gba-alpha3"?gbaInstalled:key=="gbc-alpha"?gbcInstalled:key=="snes-alpha2"?snesInstalled:key=="saturn-zero3"?saturnInstalled:key=="hyper-max"?hyperMaxInstalled:true;
            bool ready=card.playable&&installed;
            label(p,ready?"Ready to Play":"In Development",cx-821,top+139,ready?0xffedc185:0xffc1bbc9,500);
            label(p,std::to_string(lastCard+1)+" / "+std::to_string(collectionCards.size()),cx+782,top+139,0xffc6c4db,160,true);
            picture(textures[21],cx-365,top+358,730,276,factor);
            for(const auto &place:logoPlaces(cx,top)){
                const auto index=logoIndex(place.card);const auto &source=content[index];
                const Uint8 shade=Uint8(166+89*place.depth);
                if (index == hyperMaxTitleCard && !textures[index]) {
                    vertical(place.x,place.y,place.w,place.h,factor,0xff162f46,0xff101827);
                    outline(place.x,place.y,place.w,place.h,8,factor,0xff66d5c4);
                    p.rect(place.x+8,place.y+8,place.w-16,3,0xffe6ab59);
                    label(p,"HYPER",place.x+place.w/2,place.y+place.h*.22f,0xffbcecdf,place.w-26,true);
                    label(p,"ALPHA MAX",place.x+place.w/2,place.y+place.h*.56f,0xfff5d6a0,place.w-26,true);
                } else {
                    const float width=place.w*(place.card==alpha3CardIndex?mixReveal.horizontalScale():1.f);
                    if(width>.25f)picture(textures[index],place.x+(place.w-width)/2,place.y,width,place.h,factor,shade,&source);
                }
            }
            p.rect(cx-873,top+662,1746,2,0xffe28726);
            p.rect(cx-870,top+666,1740,273,0x66040712);
            const bool gameFocused=selection<collectionCards.size();
            vertical(cx-838,top+681,1676,75,factor,gameFocused?0xffd2d2f5:0xff9995bc,gameFocused?0xff655785:0xff514b69);
            outline(cx-839,top+680,1678,77,10,factor,0xfff1ecff);outline(cx-837,top+682,1674,73,9,factor,0xffe1d8ff);
            p.rect(cx-828,top+684,1656,2,0x80ffffff);
            label(p,"Game",cx-676,top+701,0xffffffff,330);
            label(p,"<",cx-196,top+699,0xffffc44b,80);
            label(p,card.title,cx-120,top+702,0xffffffff,850);
            label(p,">",cx+718,top+699,0xffffc44b,80);
            label(p,key=="saturn-zero3"?"Language":"Game Version",cx-676,top+792,0xffffffff,420);
            const std::string_view id=card.id;
            label(p,id=="publicity"?"USA (Capcom Power System Changer) / JAPAN":id=="upper"?"PlayStation 2 / NAOMI / Dreamcast":id=="saturn-zero3"?(saturnEnglish?"English":"Japanese"):id=="hyper-max"?"MAX Fan Edition":id=="sfz3mix"?mixVersionLabel:id=="zero2alpha"?"Japanese Version":id=="gbc-alpha"?"Game Boy Color - USA":id=="gba-alpha3"?"Game Boy Advance - USA":"English Version",cx-120,top+792,0xffeeeaf7,930);
            if(id=="upper"||id=="saturn-zero3")label(p,">",cx+718,top+790,0xffffc44b,80);
            label(p,"Player",cx-676,top+868,0xffffffff,420);label(p,"P1",cx-120,top+868,0xffeeeaf7,930);
            if(!notice.empty())label(p,notice,cx,top+917,0xffffc878,1600,true);
            p.rect(0,top+963,extent.w,65,0xe1433f65);p.rect(0,top+963,extent.w,2,0xffbdb5dc);p.rect(0,top+1026,extent.w,2,0xff1a1830);
            label(p,"Choose a game.",cx-880,top+983,0xffffffff,270);
            for(const auto &action:carouselFooter){const float x=cx+action.center;const bool focused=selection==action.id;
                if(focused){vertical(x-action.width/2-13,top+968,action.width+26,52,factor,0x807b72b1,0xa02b2448);p.rect(x-action.width/2-13,top+1020,action.width+26,3,0xffffbb4a);}
                label(p,action.name,x,top+983,action.id==menuTraining?0xffaaa5bd:focused?0xffffce82:0xffffffff,action.width,true);
            }
            if(selection==menuQuit)p.rect(cx+762,top+69,74,38,0xff281b25);
            label(p,"EXIT",cx+799,top+73,selection==menuQuit?0xffffd284:0xff402212,68,true);
            label(p,"LEFT / RIGHT  Select game     ENTER / A  Confirm     UP / DOWN  Navigation     ESC / B  Settings",cx,top+1031,0xffe0d4da,1750,true);
        });
    }
    bool overMixSlot(float x,float y,float width,float height)const{
        if(!mixAvailable()||width<=0||height<=0)return false;
        const float scale=std::min(width/1920.f,height/1080.f),cx=width/(2*scale),top=(height/scale-1080)/2;
        x/=scale;y/=scale;
        auto places=logoPlaces(cx,top);
        for(auto i=places.rbegin();i!=places.rend();++i)
            if(x>=i->x&&x<=i->x+i->w&&y>=i->y&&y<=i->y+i->h)return i->card==alpha3CardIndex;
        return false;
    }
    int hit(float x,float y,float width,float height)const{
        const float scale=std::min(width/1920.f,height/1080.f),cx=width/(2*scale),top=(height/scale-1080)/2;
        x/=scale;y=y/scale-top;
        if(y>=65&&y<=112&&x>=cx+750&&x<=cx+850)return menuQuit;
        if(y>=963&&y<=1028){
            for(const auto &action:carouselFooter)
                if(std::abs(x-cx-action.center)<=action.width/2+13)return action.id;
            return -1;
        }
        if(y>=680&&y<=758){
            if(x>=cx-219&&x<=cx-151)return int((lastCard+collectionCards.size()-1)%collectionCards.size());
            if(x>=cx+691&&x<=cx+780)return int((lastCard+1)%collectionCards.size());
            if(x>=cx-840&&x<=cx+840)return int(lastCard);
        }
        if(y>=777&&y<=838&&x>=cx-160&&x<=cx+800&&(std::string_view(collectionCards[lastCard].id)=="upper"||std::string_view(collectionCards[lastCard].id)=="saturn-zero3"))return int(lastCard);
        auto places=logoPlaces(cx,0);
        for(auto i=places.rbegin();i!=places.rend();++i)if(x>=i->x-12&&x<=i->x+i->w+12&&y>=i->y-12&&y<=i->y+i->h+12)return int(i->card);
        return -1;
    }
};
}
