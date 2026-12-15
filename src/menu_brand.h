#pragma once
#include <algorithm>
#include <SDL3/SDL.h>
#include <filesystem>
#include <fstream>
#include <vector>
#include <cstring>
#include <stdexcept>

namespace alpha {
// The overlay borrows this texture. Keep the owner alive until after drawing.
class MenuBrand {
    SDL_Texture* texture_=nullptr;
    SDL_FRect visible_{};
public:
    explicit MenuBrand(SDL_Renderer* renderer,std::filesystem::path folder={},const char* filename="anthology-logo.rgba") {
        if(folder.empty()) {
            const char* base=SDL_GetBasePath();
            if(!base)throw std::runtime_error(SDL_GetError());
            folder=std::filesystem::path(reinterpret_cast<const char8_t*>(base))/"data/menu";
        }
        const auto path=folder/filename;
        std::ifstream f(path,std::ios::binary|std::ios::ate);
        if(!f||f.tellg()<16||f.tellg()>64*1024*1024)
            throw std::runtime_error("Missing or invalid Alpha Anthology menu logo: "+path.string());
        std::vector<unsigned char> bytes(std::size_t(f.tellg()));f.seekg(0);
        f.read(reinterpret_cast<char*>(bytes.data()),bytes.size());
        auto u32=[&](unsigned at){return unsigned(bytes[at])|(unsigned(bytes[at+1])<<8)|(unsigned(bytes[at+2])<<16)|(unsigned(bytes[at+3])<<24);};
        const unsigned w=u32(8),h=u32(12);
        if(!f||std::memcmp(bytes.data(),"AAMENU1\0",8)||!w||!h||w>4096||h>4096||bytes.size()!=16+std::size_t(w)*h*4)
            throw std::runtime_error("Invalid Alpha Anthology menu logo");
        // Ignore barely visible scan noise when centring the supplied artwork.
        // All source pixels, including that noise, remain in the texture.
        unsigned left=w,top=h,right=0,bottom=0;
        for(unsigned y=0;y<h;++y)for(unsigned x=0;x<w;++x)if(bytes[16+(std::size_t(y)*w+x)*4+3]>=16){
            left=std::min(left,x);top=std::min(top,y);right=std::max(right,x+1);bottom=std::max(bottom,y+1);
        }
        if(right<=left||bottom<=top)throw std::runtime_error("Empty menu logo");
        visible_={float(left),float(top),float(right-left),float(bottom-top)};
        texture_=SDL_CreateTexture(renderer,SDL_PIXELFORMAT_RGBA32,SDL_TEXTUREACCESS_STATIC,int(w),int(h));
        if(!texture_||!SDL_UpdateTexture(texture_,nullptr,bytes.data()+16,int(w)*4)) {
            SDL_DestroyTexture(texture_);texture_=nullptr;throw std::runtime_error(SDL_GetError());
        }
        SDL_SetTextureBlendMode(texture_,SDL_BLENDMODE_BLEND);
        SDL_SetTextureScaleMode(texture_,SDL_SCALEMODE_LINEAR);
    }
    ~MenuBrand(){SDL_DestroyTexture(texture_);}
    MenuBrand(const MenuBrand&)=delete;
    MenuBrand& operator=(const MenuBrand&)=delete;
    SDL_Texture* texture()const{return texture_;}
    SDL_FRect visibleBounds()const{return visible_;}
};
}
