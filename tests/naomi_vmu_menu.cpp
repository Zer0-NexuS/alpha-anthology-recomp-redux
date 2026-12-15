#define SDL_MAIN_HANDLED
#include <SDL3/SDL_main.h>
#include "../src/naomi/vmu_menu.h"
#include "../src/menu_brand.h"
#include "recomp_hostkit/overlay_sdl.hpp"
#include <iostream>
int main(int argc,char**argv)try{
 if(argc!=3)return 2;SDL_SetMainReady();if(!SDL_Init(SDL_INIT_VIDEO))throw std::runtime_error(SDL_GetError());auto* window=SDL_CreateWindow("VMU review",1920,1080,0);auto* renderer=SDL_CreateRenderer(window,nullptr);if(!renderer)throw std::runtime_error(SDL_GetError());unsigned player=0,inserted=0,exported=0,ejected=0;
 alpha::naomi::VmuMenuActions actions{[&]{return std::to_string(player+1);},[&]{return player?"EMPTY":"INSERTED";},[&](int){player^=1;},[&]{++inserted;},[&]{++exported;},[&]{++ejected;}};
 auto page=alpha::naomi::vmu_page(actions);if(page.rows.size()!=5||page.rows[0].value()!="1")throw std::runtime_error("VMU page contract differs");page.rows[2].activate();page.rows[3].activate();page.rows[4].activate();if(inserted!=1||exported!=1||ejected!=1)throw std::runtime_error("VMU actions are disconnected");
 {alpha::MenuBrand brand(renderer,argv[1]);rhk::ui::SdlOverlay overlay(renderer);overlay.set_brand(brand.texture());rhk::ui::Theme theme;theme.brand_title="ALPHA ANTHOLOGY";theme.brand_subtitle="STREET FIGHTER ZERO 3 UPPER / NAOMI";rhk::ui::Menu menu([&](auto){return alpha::naomi::vmu_page(actions);},theme);menu.open(true,"vmu");std::filesystem::path dir=argv[2];std::filesystem::create_directories(dir);
 for(unsigned p=0;p<2;++p){player=p;SDL_SetRenderDrawColor(renderer,12,15,23,255);SDL_RenderClear(renderer);overlay.draw(menu);auto* image=SDL_RenderReadPixels(renderer,nullptr);if(!image||!SDL_SaveBMP(image,(dir/("VMU_Player"+std::to_string(p+1)+".bmp")).string().c_str()))throw std::runtime_error(SDL_GetError());SDL_DestroySurface(image);SDL_RenderPresent(renderer);}}
 SDL_DestroyRenderer(renderer);SDL_DestroyWindow(window);SDL_Quit();std::cout<<"{\"passed\":true,\"shared_production_page\":true,\"player_pages\":2,\"all_actions_bound\":true,\"windows_execution\":false}\n";
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}
