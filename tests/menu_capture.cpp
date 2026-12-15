#include "anthology_carousel.h"
#include <algorithm>
#include <iostream>
#include <memory>
#include <stdexcept>

int main(int argc,char **argv) try {
    if (argc!=3) return 2;
    if (!SDL_Init(0)) throw std::runtime_error(SDL_GetError());
    const std::unique_ptr<SDL_Surface, decltype(&SDL_DestroySurface)> canvas(
        SDL_CreateSurface(1920,1080,SDL_PIXELFORMAT_RGBA32),SDL_DestroySurface);
    if (!canvas) throw std::runtime_error(SDL_GetError());
    const std::unique_ptr<SDL_Renderer, decltype(&SDL_DestroyRenderer)> renderer(
        SDL_CreateSoftwareRenderer(canvas.get()),SDL_DestroyRenderer);
    if (!renderer) throw std::runtime_error(SDL_GetError());
    alpha::AnthologyCarousel carousel(renderer.get(),argv[1]);
    rhk::ui::SdlOverlay overlay(renderer.get());
    const auto card=std::find_if(alpha::collectionCards.begin(),alpha::collectionCards.end(),
        [](const auto &item){return std::string_view(item.id)=="hyper-max";});
    if (card==alpha::collectionCards.end()) throw std::runtime_error("HYPER MAX card missing");
    const auto index=unsigned(card-alpha::collectionCards.begin());
    carousel.update(1,index);
    if (!SDL_SetRenderDrawColor(renderer.get(),20,20,20,255) || !SDL_RenderClear(renderer.get()))
        throw std::runtime_error(SDL_GetError());
    carousel.draw(overlay,index,"",true,true,true,true,true,true,true);
    if (!SDL_RenderPresent(renderer.get()) || !SDL_SaveBMP(canvas.get(),argv[2]))
        throw std::runtime_error(SDL_GetError());
    return 0;
} catch (const std::exception &error) {
    std::cerr << error.what() << '\n';
    return 1;
}
