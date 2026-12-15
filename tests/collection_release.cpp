#include "anthology_carousel.h"
#include "anthology_timing.h"
#include "exit_game_prompt.h"
#include "menu_brand.h"
#include "recomp_hostkit/clock.hpp"

#include <iostream>
#include <memory>

namespace {
void require(bool value, const char* problem) {
    if (!value) throw std::runtime_error(problem);
}

void checkClock() {
    const rhk::TickRate clock{alpha::gameRateNumerator, alpha::gameRateDenominator};
    rhk::net::u64 epoch = 1000;
    for (unsigned frame = 1; frame <= 120; ++frame) {
        const auto elapsed = alpha::gameTimeNs(frame) + 1;
        require(clock.time_ns(frame) + 1 == elapsed, "Collection tick rate changed");
        const auto next = rhk::deadline(clock, epoch + elapsed, epoch, frame - 1);
        require(!next.stalled && next.target == frame, "Collection startup clock missed a frame");
    }
    rhk::net::Identity identity{"alpha-anthology", "state", "pads"};
    identity.tick_numerator = alpha::gameRateNumerator;
    identity.tick_denominator = alpha::gameRateDenominator;
    rhk::net::fingerprint(identity);
    std::cout << "Collection startup and identity clocks passed\n";
}

using Surface = std::unique_ptr<SDL_Surface, decltype(&SDL_DestroySurface)>;

void checkExitPrompt() {
    using rhk::ui::Key;
    unsigned exits=0;
    rhk::ui::Menu menu([&](auto id){
        if(id==alpha::exitGamePageId)return alpha::exitGamePage(menu,[&]{++exits;menu.close(true);});
        return rhk::ui::Page{};
    });
    alpha::requestGameExit(menu);
    require(menu.is_open()&&menu.page()==alpha::exitGamePageId,"Window close skipped the exit question");
    menu.key(Key::Accept);
    require(!menu.is_open()&&exits==0,"Default No closed the game");
    menu.open(true,"pause");
    alpha::requestGameExit(menu);
    menu.key(Key::Back);
    require(menu.is_open()&&menu.page()=="pause"&&exits==0,"Cancel lost the pause menu");
    alpha::requestGameExit(menu);
    alpha::requestGameExit(menu);
    menu.key(Key::Down);
    menu.key(Key::Accept);
    require(!menu.is_open()&&exits==1,"Yes failed to close the game exactly once");
    std::cout << "Game exit confirmation defaults to No and closes once on Yes\n";
}

Surface drawMenu(const std::filesystem::path& folder) {
    Surface canvas(SDL_CreateSurface(1920, 1080, SDL_PIXELFORMAT_RGBA32), SDL_DestroySurface);
    require(bool(canvas), SDL_GetError());
    const std::unique_ptr<SDL_Renderer, decltype(&SDL_DestroyRenderer)> renderer(
        SDL_CreateSoftwareRenderer(canvas.get()), SDL_DestroyRenderer);
    require(bool(renderer), SDL_GetError());
    alpha::MenuBrand brand(renderer.get(), folder);
    alpha::AnthologyCarousel carousel(renderer.get(), folder);
    rhk::ui::SdlOverlay overlay(renderer.get());
    overlay.set_brand(brand.texture());
    const auto card = std::find_if(alpha::collectionCards.begin(), alpha::collectionCards.end(),
        [](const auto& item) { return std::string_view(item.id) == "hyper-max"; });
    require(card != alpha::collectionCards.end() && card->playable, "HYPER MAX card is missing or disabled");
    const auto index = unsigned(card - alpha::collectionCards.begin());
    carousel.update(1.0, index);
    for(const auto &action:alpha::carouselFooter)
        require(carousel.hit(960+action.center,995,1920,1080)==int(action.id),"A carousel button's hit area moved");
    require(SDL_SetRenderDrawColor(renderer.get(), 20, 20, 20, 255), SDL_GetError());
    require(SDL_RenderClear(renderer.get()), SDL_GetError());
    carousel.draw(overlay, index, "", true, true, true, true, true, true, true);
    require(SDL_RenderPresent(renderer.get()), SDL_GetError());
    return canvas;
}
}

int main(int argc, char** argv) try {
    if (argc != 4) return 2;
    checkClock();
    checkExitPrompt();
    require(SDL_Init(0), SDL_GetError());
    const auto pixels = drawMenu(argv[1]);
    const auto fallback = drawMenu(argv[2]);
    std::size_t changed = 0;
    for (int y = 455; y != 585; ++y) {
        const auto* row = static_cast<const Uint32*>(pixels->pixels) + y * pixels->pitch / sizeof(Uint32);
        const auto* control = static_cast<const Uint32*>(fallback->pixels) + y * fallback->pitch / sizeof(Uint32);
        for (int x = 860; x != 1060; ++x) changed += row[x] != control[x];
    }
    require(changed >= 10000, "HYPER MAX carousel rendered fallback instead of supplied artwork");
    unsigned white=0,black=0;
    for(int y=72;y<103;++y){
        const auto* row=static_cast<const Uint32*>(pixels->pixels)+y*pixels->pitch/sizeof(Uint32);
        for(int x=880;x<1040;++x){
            const auto rgb=row[x]&0xffffffu;
            white+=rgb==0xffffffu;
            black+=rgb==0;
        }
    }
    require(white>70&&black>25,"Select Game needs a white face and black drop shadow");
    require(SDL_SaveBMP(pixels.get(), argv[3]), SDL_GetError());
    std::cout << "HYPER MAX carousel artwork passed\n";
    return 0;
} catch (const std::exception& problem) {
    std::cerr << problem.what() << '\n';
    return 1;
}
