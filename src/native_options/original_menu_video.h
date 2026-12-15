#pragma once
#include "original_gold_menu.h"
#include "original_display.h"
#include <SDL3/SDL.h>
#include <array>
#include <filesystem>
#include <vector>
#include <memory>

namespace alpha::native_options {
class OriginalColorVideo;

struct OriginalMenuResources {
    std::filesystem::path directory;
    OriginalMenuTitle title=OriginalMenuTitle::Gold;
    std::vector<uint8_t> module, elf, resident, sounds, externalData;
    std::array<std::vector<uint8_t>, 3> pictures;
    explicit OriginalMenuResources(const std::filesystem::path& directory,OriginalMenuTitle=OriginalMenuTitle::Gold);
    OriginalMenuResources(const std::filesystem::path& directory,bool alpha2,bool zero2alpha=false)
        :OriginalMenuResources(directory,originalMenuTitle(alpha2,zero2alpha)){}
};

class OriginalMenuVideo {
    SDL_Renderer* renderer;
    std::array<SDL_Texture*, 3> textures{};
    std::array<SDL_FRect, 16> iconSources{};
    bool linear=false;
    std::unique_ptr<OriginalColorVideo> colorVideo;
public:
    OriginalMenuVideo(SDL_Renderer*, const OriginalMenuResources&);
    ~OriginalMenuVideo();
    OriginalMenuVideo(const OriginalMenuVideo&) = delete;
    OriginalMenuVideo& operator=(const OriginalMenuVideo&) = delete;
    void draw(const OriginalGoldMenu&, int width, int height, bool wide,
              const OriginalDisplayProjection* display=nullptr);
};

}
