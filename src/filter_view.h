#pragma once
#include "display_prefs.h"
#include <SDL3/SDL.h>
namespace alpha {
class FilterView {
    SDL_Texture *sharp_=nullptr;
    int width_=0,height_=0;
    static void check(bool ok){if(!ok)throw std::runtime_error(SDL_GetError());}
public:
    ~FilterView(){SDL_DestroyTexture(sharp_);}
    void draw(SDL_Renderer* renderer,SDL_Texture* texture,int width,int height,
              const SDL_FRect& dest,unsigned flags){
        using D=DisplayPrefs;
        unsigned n=0;
        auto sample=[&](SDL_Texture* src,SDL_ScaleMode mode){
            check(SDL_SetTextureBlendMode(src,n?SDL_BLENDMODE_BLEND:SDL_BLENDMODE_NONE));
            check(SDL_SetTextureAlphaMod(src,Uint8(255/(++n))));
            check(SDL_SetTextureScaleMode(src,mode));
            check(SDL_RenderTexture(renderer,src,nullptr,&dest));
            check(SDL_SetTextureAlphaMod(src,255));
            check(SDL_SetTextureBlendMode(src,SDL_BLENDMODE_NONE));
        };
        if(flags&D::linear)sample(texture,SDL_SCALEMODE_LINEAR);
        if(flags&D::sharp){
            if(!sharp_||width_!=2*width||height_!=2*height){
                SDL_DestroyTexture(sharp_);
                width_=2*width;height_=2*height;
                sharp_=SDL_CreateTexture(renderer,SDL_PIXELFORMAT_ABGR8888,SDL_TEXTUREACCESS_TARGET,width_,height_);
                check(sharp_!=nullptr);
            }
            auto* saved=SDL_GetRenderTarget(renderer);
            check(SDL_SetTextureScaleMode(texture,SDL_SCALEMODE_NEAREST));
            check(SDL_SetRenderTarget(renderer,sharp_));
            bool ok=SDL_RenderTexture(renderer,texture,nullptr,nullptr);
            check(SDL_SetRenderTarget(renderer,saved));check(ok);
            sample(sharp_,SDL_SCALEMODE_LINEAR);
        }
        if(!n||(flags&D::nearest))sample(texture,SDL_SCALEMODE_NEAREST);
    }
};
}
