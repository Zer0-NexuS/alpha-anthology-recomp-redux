#define SDL_MAIN_HANDLED
#include <SDL3/SDL_main.h>
#include "../src/native_launch_menu.h"
#include "../src/menu_brand.h"
#include "recomp_hostkit/overlay_sdl.hpp"
#include <iostream>
int main(int argc,char**argv)try{
 if(argc!=3)return 2;SDL_SetMainReady();if(!SDL_Init(SDL_INIT_VIDEO))throw std::runtime_error(SDL_GetError());
 auto*w=SDL_CreateWindow("Language review",1920,1080,0);auto*r=SDL_CreateRenderer(w,nullptr);if(!r)throw std::runtime_error(SDL_GetError());
 auto language=alpha::GameLanguage::English;unsigned starts=0;auto page=[&]{return alpha::nativeLaunchPage("NAOMI - ZERO 3 UPPER",[&]{return language;},[&]{++starts;},[&]{language=language==alpha::GameLanguage::English?alpha::GameLanguage::Japanese:alpha::GameLanguage::English;});};
 auto p=page();if(p.rows.size()!=2||p.rows[1].value()!="English")throw std::runtime_error("Missing default English choice");p.rows[1].adjust(-1);if(p.rows[1].value()!="Japanese")throw std::runtime_error("Japanese choice failed");p.rows[0].activate();if(starts!=1)throw std::runtime_error("Start action disconnected");p.rows[1].activate();
 {alpha::MenuBrand brand(r,argv[1]);rhk::ui::SdlOverlay overlay(r);overlay.set_brand(brand.texture());rhk::ui::Theme theme;theme.brand_title="ALPHA ANTHOLOGY";theme.brand_subtitle="STREET FIGHTER ALPHA COLLECTION";rhk::ui::Menu menu([&](auto){return page();},theme);menu.open(true,"naomi-launch");menu.select(1);std::filesystem::create_directories(argv[2]);
  for(unsigned i=0;i<2;++i){SDL_SetRenderDrawColor(r,12,15,23,255);SDL_RenderClear(r);overlay.draw(menu);auto*image=SDL_RenderReadPixels(r,nullptr);auto path=std::filesystem::path(argv[2])/(i?"NAOMI_Language_Japanese.bmp":"NAOMI_Language_English.bmp");if(!image||!SDL_SaveBMP(image,path.string().c_str()))throw std::runtime_error(SDL_GetError());SDL_DestroySurface(image);SDL_RenderPresent(r);language=alpha::GameLanguage::Japanese;}}
 SDL_DestroyRenderer(r);SDL_DestroyWindow(w);SDL_Quit();std::cout<<"Shared production language page: English/Japanese choice and launch action passed. Windows_execution=false\n";
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}
