#include "original_menu_video.h"
#include "original_asset_identity.h"
#include "original_color_video.h"
#include "original_alpha2_color_identity176.h"
#include "original_zero2alpha_color_identity178.h"
#include "original_alpha_color_identity179.h"
#include "original_alpha3_color_identity181.h"
#include "original_alpha3_frame_identity181.h"
#include "original_upper_frame_identity182.h"
#include "original_upper_color_identity182.h"
#include "original_hyper_frame_identity183.h"
#include "original_gemfighter_color_identity184.h"
#include <sodium.h>
#include <algorithm>
#include <cstring>
#include <fstream>
#include <stdexcept>

namespace alpha::native_options {
namespace {
uint32_t little32(const uint8_t* bytes) {
    return uint32_t(bytes[0]) | uint32_t(bytes[1]) << 8
         | uint32_t(bytes[2]) << 16 | uint32_t(bytes[3]) << 24;
}

std::vector<uint8_t> readAsset(const std::filesystem::path& directory, const AssetIdentity& identity) {
    std::ifstream input(directory / identity.name, std::ios::binary | std::ios::ate);
    if (!input || input.tellg() != identity.bytes)
        throw std::runtime_error(std::string("Missing original menu resource ") + identity.name);
    std::vector<uint8_t> bytes(identity.bytes);
    input.seekg(0);
    input.read(reinterpret_cast<char*>(bytes.data()), bytes.size());
    std::array<uint8_t, 32> digest;
    crypto_hash_sha256(digest.data(), bytes.data(), bytes.size());
    char text[65];
    sodium_bin2hex(text, sizeof(text), digest.data(), digest.size());
    if (!input || std::strcmp(text, identity.sha256))
        throw std::runtime_error(std::string("Original menu resource identity differs ") + identity.name);
    return bytes;
}

unsigned glyphIndex(unsigned code) {
    const unsigned lead = code >> 8;
    unsigned trail = code & 255;
    unsigned row = 2 * (lead - (lead < 0xa0 ? 0x71 : 0xb1)) + 1;
    if (trail >= 0x80) --trail;
    unsigned column;
    if (trail >= 0x9e) {
        ++row;
        column = trail - 0x7d;
    } else {
        column = trail - 0x1f;
    }
    const auto index = (row - 0x21) * 94 + column - 0x21;
    if (index >= 7808) throw std::runtime_error("Original menu font index is invalid");
    return index;
}

unsigned singleByteCode(unsigned value) {
    // Original SLUS 150C70 converts ASCII to the font's half-width row.
    if (value < 0x60) return value + 0x851f;
    if (value < 0x80) return value + 0x8520;
    if (value == 0xa5) return 0x85a3;
    return value + 0x84fe;
}
}

OriginalMenuResources::OriginalMenuResources(const std::filesystem::path& where,OriginalMenuTitle which):directory(where),title(which) {
    for (unsigned index = 0; index < pictures.size(); ++index)
        pictures[index] = readAsset(directory, originalMenuAssets[index]);
    elf = readAsset(directory, originalMenuAssets[3]);
    resident = readAsset(directory, originalMenuAssets[4]);
    module = readAsset(directory, title==OriginalMenuTitle::GemFighter?originalGemFighterModule:title==OriginalMenuTitle::Hyper?originalHyperModule:title==OriginalMenuTitle::Upper?originalUpperModule:title==OriginalMenuTitle::Alpha3?originalAlpha3Module:title==OriginalMenuTitle::Alpha?originalAlphaModule:title==OriginalMenuTitle::Zero2Alpha?originalZero2AlphaModule:title==OriginalMenuTitle::Alpha2?originalAlpha2Module:originalMenuAssets[5]);
    if(title!=OriginalMenuTitle::Hyper||std::filesystem::is_regular_file(directory/originalMenuAssets[6].name))
        sounds = readAsset(directory, originalMenuAssets[6]);
    if(title==OriginalMenuTitle::Upper)externalData=readAsset(directory,originalUpperFrameData);
    if(title==OriginalMenuTitle::Alpha3)externalData=readAsset(directory,originalAlpha3FrameData);
    if(title==OriginalMenuTitle::Hyper)externalData=readAsset(directory,originalHyperFrameData);
}

OriginalMenuVideo::OriginalMenuVideo(SDL_Renderer* target, const OriginalMenuResources& resources)
    : renderer(target) {
    try {
        for (unsigned index = 0; index < textures.size(); ++index) {
            const auto& bytes = resources.pictures[index];
            const auto width = little32(bytes.data() + 8);
            const auto height = little32(bytes.data() + 12);
            if (std::memcmp(bytes.data(), "AAMENU1\0", 8)
                || bytes.size() != 16 + size_t(width) * height * 4)
                throw std::runtime_error("Invalid original menu picture layout");
            textures[index] = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGBA32,
                SDL_TEXTUREACCESS_STATIC, int(width), int(height));
            if (!textures[index] || !SDL_UpdateTexture(textures[index], nullptr, bytes.data() + 16, int(width) * 4))
                throw std::runtime_error(SDL_GetError());
            SDL_SetTextureBlendMode(textures[index], SDL_BLENDMODE_BLEND);
            SDL_SetTextureScaleMode(textures[index], SDL_SCALEMODE_NEAREST);
        }
        constexpr unsigned descriptorOffset = 512 + 0x17eba0 - 0x100000;
        for (unsigned index = 0; index < iconSources.size(); ++index) {
            const auto data = resources.elf.data() + descriptorOffset + index * 16;
            iconSources[index] = {float(little32(data)), float(little32(data + 4)),
                                  float(little32(data + 8)), float(little32(data + 12))};
        }
        if(resources.title!=OriginalMenuTitle::Hyper)colorVideo=std::make_unique<OriginalColorVideo>(renderer,resources.directory,resources.title);
    } catch (...) {
        for (auto texture : textures) SDL_DestroyTexture(texture);
        throw;
    }
}

OriginalMenuVideo::~OriginalMenuVideo() {
    for (auto texture : textures) SDL_DestroyTexture(texture);
}

void OriginalMenuVideo::draw(const OriginalGoldMenu& menu, int width, int height, bool wide,
                             const OriginalDisplayProjection* display) {
    const bool requested=display&&display->linear;
    if(requested!=linear){
        for(auto* texture:textures)if(!SDL_SetTextureScaleMode(texture,requested?SDL_SCALEMODE_LINEAR:SDL_SCALEMODE_NEAREST))
            throw std::runtime_error(SDL_GetError());
        linear=requested;
    }
    const float screenWidth = wide ? float(width) : std::min(float(width), height * 4.f / 3.f);
    const float screenHeight = wide ? float(height) : std::min(float(height), width * 3.f / 4.f);
    const float left = (width - screenWidth) / 2;
    const float top = (height - screenHeight) / 2;
    const float originalWidth = screenHeight * 4.f / 3.f;
    const float originalLeft = (width - originalWidth) / 2;
    const float horizontal = originalWidth / 640;
    const float vertical = screenHeight / 448;
    SDL_SetRenderDrawColor(renderer, 16, 16, 16, 255);
    const SDL_FRect backdrop{left, top, screenWidth, screenHeight};
    SDL_RenderFillRect(renderer, &backdrop);
    const auto background=display?display->scene({originalLeft,top,originalWidth,screenHeight})
                                :Viewport{originalLeft,top,originalWidth,screenHeight};
    const SDL_FRect original{float(background.x),float(background.y),float(background.width),float(background.height)};
    SDL_RenderTexture(renderer, textures[1], nullptr, &original);
    if(colorVideo)colorVideo->draw(menu.colorPreviewData(),original,linear);

    auto drawText = [&](const TextCommand& command) {
        SDL_SetTextureColorMod(textures[2], std::min(255u, (command.color & 255) * 2),
            std::min(255u, (command.color >> 8 & 255) * 2),
            std::min(255u, (command.color >> 16 & 255) * 2));
        SDL_SetTextureAlphaMod(textures[2], std::min(255u, (command.color >> 24) * 2));
        float x = float(command.x), y = float(command.y);
        for (unsigned at = 0; at < command.shiftJis.size();) {
            const auto first = command.shiftJis[at++];
            if (first == 10) {
                x = float(command.x);
                y += command.height;
                continue;
            }
            const bool single = first < 0x80 || (first >= 0xa0 && first < 0xe0);
            unsigned code;
            if (single) {
                code = singleByteCode(first);
            } else {
                if (at == command.shiftJis.size()) throw std::runtime_error("Truncated original menu Shift-JIS text");
                code = unsigned(first) << 8 | command.shiftJis[at++];
            }
            const auto index = glyphIndex(code);
            const float sourceWidth = single ? 10.f : 20.f;
            const float glyphWidth = single ? command.width / 2.f : float(command.width);
            SDL_FRect source{float(index % 64 * 20), float(index / 64 * 20), sourceWidth, 20};
            SDL_FRect destination{originalLeft + x * horizontal, top + y * vertical,
                                  glyphWidth * horizontal, command.height * vertical};
            SDL_RenderTexture(renderer, textures[2], &source, &destination);
            x += glyphWidth;
        }
    };
    auto drawIcon = [&](const IconCommand& icon) {
        const SDL_FRect destination{originalLeft + icon.x * horizontal, top + icon.y * vertical,
                                    icon.width * horizontal, icon.height * vertical};
        SDL_RenderTexture(renderer, textures[0], &iconSources.at(icon.index), &destination);
    };
    for (const auto& draw : menu.drawOrder) {
        switch (draw.kind) {
        case DrawOrder::Text:
            drawText(menu.texts.at(draw.index));
            break;
        case DrawOrder::Icon:
            drawIcon(menu.icons.at(draw.index));
            break;
        case DrawOrder::Rectangle: {
            const auto& rectangle = menu.rectangles.at(draw.index);
            SDL_SetRenderDrawColor(renderer, rectangle.color & 255, rectangle.color >> 8 & 255,
                rectangle.color >> 16 & 255, std::min(255u, (rectangle.color >> 24) * 2));
            const SDL_FRect destination{originalLeft + rectangle.x * horizontal,
                top + rectangle.y * vertical, rectangle.width * horizontal, rectangle.height * vertical};
            SDL_RenderFillRect(renderer, &destination);
            break;
        }
        }
    }
    if (!menu.storageStatus.empty()) {
        TextCommand status;
        status.x=160;status.y=404;status.width=20;status.height=20;status.color=0x80808080;
        status.shiftJis.assign(menu.storageStatus.begin(),menu.storageStatus.end());
        drawText(status);
    }
    if(display&&display->integerPixels&&(display->sceneWidth!=640||display->sceneHeight!=448)
       &&menu.state()[1]==4&&menu.state()[2]==1){
        TextCommand status;status.x=130;status.y=404;status.width=20;status.height=20;status.color=0x80808080;
        constexpr char note[]="INTEGER PIXEL MODE USES 100% RATIO";
        status.shiftJis.assign(note,note+sizeof(note)-1);drawText(status);
    }
}

}
