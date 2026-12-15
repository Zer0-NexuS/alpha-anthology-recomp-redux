#pragma once

#include <SDL3/SDL.h>
#include <array>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <memory>
#include <stdexcept>
#include <utility>
#include <vector>

namespace alpha {

class HyperMaxTitleBadge {
    using Texture = std::unique_ptr<SDL_Texture, decltype(&SDL_DestroyTexture)>;
    Texture texture{nullptr, SDL_DestroyTexture};
    std::filesystem::path source;

    static Texture load(SDL_Renderer* renderer, const std::filesystem::path& path) {
        constexpr int width = 156;
        constexpr int height = 39;
        Texture result{nullptr, SDL_DestroyTexture};
        std::ifstream file(path, std::ios::binary);
        std::array<std::uint8_t, 8> header{};
        const std::array<std::uint8_t, 8> expected{156, 0, 0, 0, 39, 0, 0, 0};
        std::vector<std::uint8_t> pixels(width * height * 4);
        if (!file.read(reinterpret_cast<char*>(header.data()), header.size()) ||
            header != expected ||
            !file.read(reinterpret_cast<char*>(pixels.data()), pixels.size()) ||
            file.peek() != std::char_traits<char>::eof()) {
            throw std::runtime_error("Invalid HYPER MAX title badge");
        }
        result.reset(SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGBA32,
                                       SDL_TEXTUREACCESS_STATIC, width, height));
        if (!result ||
            !SDL_UpdateTexture(result.get(), nullptr, pixels.data(), width * 4) ||
            !SDL_SetTextureBlendMode(result.get(), SDL_BLENDMODE_BLEND) ||
            !SDL_SetTextureScaleMode(result.get(), SDL_SCALEMODE_NEAREST)) {
            throw std::runtime_error(SDL_GetError());
        }
        return result;
    }

public:
    void draw(SDL_Renderer* renderer, const std::filesystem::path& data,
              const SDL_FRect& frame, int sceneWidth,
              std::uint16_t programState, std::uint16_t titlePhase) {
        const bool pressStart = programState == 6 && titlePhase == 2;
        const bool chooseMode = programState == 4 && titlePhase == 0;
        if (!pressStart && !chooseMode) return;
        auto path = data / "max-title-badge.rgba";
        if (source != path) {
            texture = load(renderer, path);
            source = std::move(path);
        }
        constexpr float badgeWidth = 156;
        constexpr float badgeHeight = 39;
        constexpr float badgeLeft = 188;
        constexpr float badgeTop = 130;
        const float horizontalScale = frame.w / sceneWidth;
        const float verticalScale = frame.h / 224.0f;
        const float nativeLeft = (sceneWidth - 384) / 2.0f;
        const SDL_FRect dest{frame.x + (nativeLeft + badgeLeft) * horizontalScale,
                             frame.y + badgeTop * verticalScale,
                             badgeWidth * horizontalScale,
                             badgeHeight * verticalScale};
        if (!SDL_RenderTexture(renderer, texture.get(), nullptr, &dest)) {
            throw std::runtime_error(SDL_GetError());
        }
    }
};

} // namespace alpha
