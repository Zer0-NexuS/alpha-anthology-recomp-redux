#define SDL_MAIN_HANDLED
#include <SDL3/SDL_main.h>
#include "../src/anthology_carousel.h"
#include "../src/saturn_launcher.h"
#include <iostream>
int main(int argc,char** argv){
    if(argc!=5)return 2;SDL_SetMainReady();SDL_Window* window=nullptr;SDL_Renderer* renderer=nullptr;int result=1;
    try{
        if(!SDL_Init(SDL_INIT_VIDEO))throw std::runtime_error(SDL_GetError());
        window=SDL_CreateWindow("Saturn carousel validation",1920,1080,0);if(!window)throw std::runtime_error(SDL_GetError());
        renderer=SDL_CreateRenderer(window,nullptr);if(!renderer)throw std::runtime_error(SDL_GetError());
        {
            rhk::ui::SdlOverlay overlay(renderer);alpha::AnthologyCarousel carousel(renderer,argv[1]);
            constexpr std::string_view order[]{"alpha2","zero2alpha","alpha2gold","alpha3"};
            for(unsigned i=0;i<4;++i)if(alpha::collectionCards[i+1].id!=order[i])throw std::runtime_error("Required Alpha 2 through Alpha 3 order changed");
            unsigned selected=0;for(unsigned i=0;i<alpha::collectionCards.size();++i)if(std::string_view(alpha::collectionCards[i].id)=="saturn-zero3")selected=i;
            if(!selected||!alpha::SaturnLauncher::available(argv[2]))throw std::runtime_error("Saturn carousel component or files missing");
            carousel.update(1,selected);SDL_SetRenderDrawColor(renderer,0,0,0,255);SDL_RenderClear(renderer);
            carousel.draw(overlay,selected,"",true,true,true,true,true);
            auto* image=SDL_RenderReadPixels(renderer,nullptr);if(!image)throw std::runtime_error(SDL_GetError());
            bool saved=SDL_SaveBMP(image,argv[4]);SDL_DestroySurface(image);if(!saved)throw std::runtime_error(SDL_GetError());SDL_RenderPresent(renderer);
            alpha::SaturnLauncher launcher;const std::vector<std::string> extra{"--fast","--stop-cycles","3000000"};launcher.launch(argv[2],argv[3],extra);
            if(!launcher.active())throw std::runtime_error("Saturn process did not start");
            const auto deadline=SDL_GetTicks()+30000;std::optional<int> status;
            while(launcher.active()){if(SDL_GetTicks()>deadline)throw std::runtime_error("Saturn process did not return");status=launcher.poll();SDL_PumpEvents();SDL_Delay(5);}
            if(!status||*status)throw std::runtime_error("Saturn process returned an error");
            if(carousel.selectedCard()!=selected)throw std::runtime_error("Saturn selection changed during handoff");
            std::cout<<"{\"passed\":true,\"cards\":"<<alpha::collectionCards.size()<<",\"saturn_selected\":"<<selected<<",\"real_native_child_started\":true,\"child_exit\":0,\"source_order_preserved\":true,\"native_windows_runtime_verified\":false}\n";result=0;
        }
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';}
    SDL_DestroyRenderer(renderer);SDL_DestroyWindow(window);SDL_Quit();return result;
}
