#pragma once
#include "original_gold_menu.h"
#include <SDL3/SDL.h>
#include <filesystem>

namespace alpha::native_options {
struct ColorTileLocation;
class OriginalColorVideo {
    SDL_Renderer* renderer;
    std::vector<SDL_Texture*> masks;
    SDL_Texture* actor=nullptr;
    std::vector<uint8_t> previousObjects,previousPalette;
    std::span<const ColorTileLocation> tileLocations;
    void compose(const ColorPreviewData&);
public:
    OriginalColorVideo(SDL_Renderer*,const std::filesystem::path& directory,OriginalMenuTitle=OriginalMenuTitle::Gold);
    OriginalColorVideo(SDL_Renderer* renderer,const std::filesystem::path& directory,bool alpha2,bool zero2alpha=false)
        :OriginalColorVideo(renderer,directory,originalMenuTitle(alpha2,zero2alpha)){}
    ~OriginalColorVideo();
    void draw(const ColorPreviewData&,const SDL_FRect& destination,bool linear);
    OriginalColorVideo(const OriginalColorVideo&)=delete;
    OriginalColorVideo& operator=(const OriginalColorVideo&)=delete;
};
}
