#include "bezel_art.h"
#include "presentation_options.h"
#include <cstring>
#include <filesystem>
#include <iostream>
#include <stdexcept>

int main(int argc, char** argv) try {
    if (argc!=3) throw std::runtime_error("Expected a native frame BMP and an output directory");
    const auto need=[](bool ok,const char* reason){if(!ok)throw std::runtime_error(reason);};
    auto old=alpha::PresentationOptions::decode("ALPHA6\n1 0 0 100 0 1 1 0 1 35 1 1920 1080\n");
    need(old.original&&old.bezel,"Existing 4:3 settings must default to bezel on");
    old.bezel=false;
    need(alpha::PresentationOptions::decode(old.encode())==old,"Bezel opt-out must persist");
    constexpr int width=1920,height=1080;
    const auto rect=alpha::VideoViewport(width,height,384,224,alpha::DisplayMode::Authentic);
    auto panel=alpha::BezelPanels(width,height,rect);
    need(panel[0].w==240&&panel[1].x==1680&&panel[0].h==height,"4:3 bezel gutters differ");
    for(auto size:{std::array<int,2>{1440,1080},std::array<int,2>{1280,720}}){
        const auto wide=alpha::VideoViewport(size[0],size[1],512,224,alpha::DisplayMode::Wide);
        need(alpha::BezelPanels(size[0],size[1],wide)[0].w==0,"Bezel entered 16:9 presentation");
    }
    auto native=alpha::BezelSurface(SDL_LoadBMP(argv[1]),SDL_DestroySurface);
    need(native&&native->w==384&&native->h==224,"Expected an authentic 384x224 capture");
    auto frame=alpha::BezelSurface(SDL_CreateSurface(width,height,SDL_PIXELFORMAT_RGBA32),SDL_DestroySurface);
    auto makePicture=[&](bool show){
        auto renderer=std::unique_ptr<SDL_Renderer,decltype(&SDL_DestroyRenderer)>(
            SDL_CreateSoftwareRenderer(frame.get()),SDL_DestroyRenderer);
        need(bool(renderer),SDL_GetError());
        auto game=std::unique_ptr<SDL_Texture,decltype(&SDL_DestroyTexture)>(
            SDL_CreateTextureFromSurface(renderer.get(),native.get()),SDL_DestroyTexture);
        need(bool(game),SDL_GetError());
        SDL_SetRenderDrawColor(renderer.get(),0,0,0,255);
        SDL_RenderClear(renderer.get());
        alpha::BezelArt bezel;
        if(show)bezel.draw(renderer.get(),width,height,rect);
        const SDL_FRect viewport{float(rect.x),float(rect.y),float(rect.width),float(rect.height)};
        SDL_SetTextureScaleMode(game.get(),SDL_SCALEMODE_NEAREST);
        need(SDL_RenderTexture(renderer.get(),game.get(),nullptr,&viewport),SDL_GetError());
        need(SDL_RenderPresent(renderer.get()),SDL_GetError());
        return alpha::BezelSurface(SDL_DuplicateSurface(frame.get()),SDL_DestroySurface);
    };
    const auto off=makePicture(false),on=makePicture(true);
    for(int y=0;y<height;++y){
        const auto* a=static_cast<const unsigned char*>(off->pixels)+off->pitch*y;
        const auto* b=static_cast<const unsigned char*>(on->pixels)+on->pitch*y;
        need(std::memcmp(a+240*4,b+240*4,1440*4)==0,"Bezel changed authentic game pixels");
    }
    constexpr int sampleRow=501;
    const auto* a=static_cast<const unsigned char*>(off->pixels)+off->pitch*sampleRow;
    const auto* b=static_cast<const unsigned char*>(on->pixels)+on->pitch*sampleRow;
    need(std::memcmp(a,b,240*4)!=0&&std::memcmp(a+1680*4,b+1680*4,240*4)!=0,"Approved art must render on both sides");
    const auto out=std::filesystem::path(argv[2]);
    need(SDL_SaveBMP(on.get(),(out/"bezel-on.bmp").string().c_str()),SDL_GetError());
    need(SDL_SaveBMP(off.get(),(out/"bezel-off.bmp").string().c_str()),SDL_GetError());
    std::cout<<"RC1 bezel passed: legacy default, opt-out round trip, 16:9 gating, both panels, identical 4:3 game pixels\n";
} catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
