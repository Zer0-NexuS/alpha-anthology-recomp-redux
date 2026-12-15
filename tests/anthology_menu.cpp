#define SDL_MAIN_HANDLED
#include <SDL3/SDL_main.h>
#include "../src/anthology_carousel.h"
#include "../src/publicity_launcher.h"
#include "../src/menu_brand.h"
#include <iostream>
int main(int argc,char **argv){
 if(argc!=3)return 2;SDL_SetMainReady();SDL_Window *window=nullptr;SDL_Renderer *renderer=nullptr;int result=1;
 try{
  if(!SDL_Init(SDL_INIT_VIDEO))throw std::runtime_error(SDL_GetError());window=SDL_CreateWindow("Anthology menu review",1920,1080,0);renderer=SDL_CreateRenderer(window,nullptr);if(!window||!renderer)throw std::runtime_error(SDL_GetError());
  {
   alpha::MenuBrand brand(renderer,argv[1]);rhk::ui::SdlOverlay overlay(renderer);overlay.set_brand(brand.texture());alpha::AnthologyCarousel menu(renderer,argv[1]);const std::filesystem::path output=argv[2];std::filesystem::create_directories(output);
   auto save=[&](const char *name){auto *image=SDL_RenderReadPixels(renderer,nullptr);if(!image)throw std::runtime_error(SDL_GetError());bool ok=SDL_SaveBMP(image,(output/(std::string(name)+".bmp")).string().c_str());SDL_DestroySurface(image);if(!ok)throw std::runtime_error(SDL_GetError());SDL_RenderPresent(renderer);};
   unsigned saturn=0,maximum=0,hyper=0,alpha2=0;
   for(unsigned i=0;i<alpha::collectionCards.size();++i){std::string_view id=alpha::collectionCards[i].id;if(id=="saturn-zero3")saturn=i;if(id=="max")maximum=i;if(id=="hyper")hyper=i;if(id=="alpha2")alpha2=i;}
   if(std::string_view(alpha::collectionCards[0].id)!="publicity"||std::string_view(alpha::collectionCards[1].id)!="alpha")throw std::runtime_error("PUBLICITY must immediately precede Alpha");
   if(std::string_view(alpha::collectionCards[0].title).find("(Capcom Power System Changer)")==std::string_view::npos)throw std::runtime_error("Missing requested system name");
   menu.update(1,0);menu.draw(overlay,0,"",true,true,true,true,true,true);save("PUBLICITY_Selector");
   unsigned selectedRegion=99;auto versions=alpha::publicityVersionsPage([&](bool japan){selectedRegion=japan;});
   rhk::ui::Theme regionTheme;regionTheme.brand_title="ALPHA ANTHOLOGY";regionTheme.brand_subtitle="STREET FIGHTER ALPHA COLLECTION";
   rhk::ui::Menu regionMenu([&](std::string_view){return versions;},regionTheme);regionMenu.open(true,"publicity-versions");
   overlay.draw(regionMenu);save("PUBLICITY_Regions");versions.rows[0].activate();if(selectedRegion!=0)throw std::runtime_error("USA choice failed");versions.rows[1].activate();if(selectedRegion!=1)throw std::runtime_error("Japan choice failed");
   if(maximum+1!=hyper)throw std::runtime_error("MAX must immediately precede HYPER");
   for(auto [index,name]:std::array<std::pair<unsigned,const char*>,3>{{{alpha2,"Menu_Alpha2"},{saturn,"Menu_Saturn_Cover"},{maximum,"Menu_MAX_Before_HYPER"}}}){menu.update(1,index);menu.draw(overlay,index,"",true,true,true,true,true,true);save(name);}
   menu.drawSaturnDisc(overlay,0,"",true);save("Menu_Saturn_Disc_English");menu.drawSaturnDisc(overlay,1,"",false);save("Menu_Saturn_Disc_Japanese");
   menu.drawUpperVersions(overlay,2,"");save("Menu_Upper_Three_Discs");
   menu.drawUpperVersions(overlay,1,"",true);save("Menu_Upper_NAOMI_Ready");
   menu.drawUpperVersions(overlay,2,"",true,true);save("Menu_Upper_Dreamcast_Ready");unsigned hitChecks=0;
   for(float factor:{2.f/3,1.f,4.f/3}){
    for(int i=0;i<3;++i){if(menu.upperVersionHit((960+(i-1)*560)*factor,500*factor,1920*factor,1080*factor)!=i)throw std::runtime_error("Disc hit region selects the wrong version");++hitChecks;}
    if(menu.saturnDiscHit(570*factor,500*factor,1920*factor,1080*factor)!=0||menu.saturnDiscHit(1320*factor,825*factor,1920*factor,1080*factor)!=1)throw std::runtime_error("Saturn disc/language hit regions overlap or differ");hitChecks+=2;
   }
   std::cout<<"{\"passed\":true,\"screens_rendered\":10,\"mouse_hit_checks\":"<<hitChecks<<",\"publicity_before_alpha\":true,\"usa_japan_choices\":true,\"max_before_hyper\":true,\"actual_carousel_renderer\":true,\"naomi_ready_disc_rendered\":true,\"dreamcast_ready_disc_rendered\":true,\"windows_runtime_verified\":false,\"game_launch_tested\":false}\n";
  }result=0;
 }catch(const std::exception& e){std::cerr<<e.what()<<'\n';}
 SDL_DestroyRenderer(renderer);SDL_DestroyWindow(window);SDL_Quit();return result;
}
