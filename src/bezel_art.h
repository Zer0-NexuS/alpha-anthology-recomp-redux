#pragma once

#include "video_viewport.h"
#include <SDL3/SDL.h>
#include <array>
#include <filesystem>
#include <memory>

namespace alpha {

inline constexpr int bezelPanelWidth=240, bezelImageWidth=1920, bezelImageHeight=1080;

inline std::array<SDL_FRect,2> BezelPanels(int outputWidth,int outputHeight,Viewport game) {
    const double gameRight=game.x+game.width;
    const double gutter=std::min(game.x,outputWidth-gameRight);
    if (gutter<=0 || outputHeight<=0) return {};
    const double scale=std::min({game.height/bezelImageHeight,double(outputHeight)/bezelImageHeight,gutter/bezelPanelWidth});
    const float width=float(bezelPanelWidth*scale),height=float(bezelImageHeight*scale);
    const float y=(outputHeight-height)/2;
    return {{{float(game.x-width)/2,y,width,height},
             {float(gameRight+(outputWidth-gameRight-width)/2),y,width,height}}};
}

using BezelSurface=std::unique_ptr<SDL_Surface,decltype(&SDL_DestroySurface)>;

inline BezelSurface LoadBezelSurface() {
    const char* base=SDL_GetBasePath();
    if (!base) return {nullptr,SDL_DestroySurface};
    const auto path=(std::filesystem::u8path(base)/"data/menu/anthology-bezel.png").u8string();
    BezelSurface surface(SDL_LoadPNG(reinterpret_cast<const char*>(path.c_str())),SDL_DestroySurface);
    if (surface && (surface->w!=bezelImageWidth || surface->h!=bezelImageHeight)) surface.reset();
    return surface;
}

class BezelArt {
    std::unique_ptr<SDL_Texture,decltype(&SDL_DestroyTexture)> texture_{nullptr,SDL_DestroyTexture};
    Uint64 nextAttempt_=0;
public:
    void draw(SDL_Renderer* renderer,int width,int height,Viewport game) {
        const auto panels=BezelPanels(width,height,game);
        if (panels[0].w<=0) return;
        if (!texture_ && SDL_GetTicks()>=nextAttempt_) {
            nextAttempt_=SDL_GetTicks()+2000;
            if (const auto surface=LoadBezelSurface()) texture_.reset(SDL_CreateTextureFromSurface(renderer,surface.get()));
        }
        if (!texture_) return;
        for (unsigned side=0; side<panels.size(); ++side) {
            const SDL_FRect source{side?float(bezelImageWidth-bezelPanelWidth):0.f,0.f,
                                   float(bezelPanelWidth),float(bezelImageHeight)};
            SDL_RenderTexture(renderer,texture_.get(),&source,&panels[side]);
        }
    }
};

} // namespace alpha
