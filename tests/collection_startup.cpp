#define SDL_MAIN_HANDLED
#include "collection_startup.h"
#include "anthology_carousel.h"
#include "startup_sequence.h"
#include <cassert>
#include <iostream>
using namespace rhk::ui;
using namespace alpha;
namespace fs=std::filesystem;
int main(int argc,char**argv){
 assert(argc==3);assert(SDL_Init(SDL_INIT_VIDEO|SDL_INIT_GAMEPAD));
 auto prefs=fs::path(argv[2]);auto store=prefs/"collection-startup.ini";
 auto initial=CollectionStartup::read(prefs);assert(!initial.fullscreen&&initial.intro);
 auto surface=SDL_CreateSurface(1920,1080,SDL_PIXELFORMAT_RGBA32);assert(surface);
 auto r=SDL_CreateSoftwareRenderer(surface);assert(r);
 {
 SdlOverlay o(r); MenuBrand b(r,argv[1]);o.set_brand(b.texture());
 AnthologyCarousel car(r,argv[1],true);
 auto s=initial;
 Menu m([&](std::string_view page){
   if(page=="startup")return s.page(m,prefs);
   Page p;
   for(auto& card:collectionCards){Row r;r.id=card.id;p.rows.push_back(r);}
   for(unsigned i=menuSettings;i<=menuStartup;++i){
     Row r;r.id=std::to_string(i);
     if(i==menuStartup)r.activate=[&]{m.navigate("startup");};
     r.adjust=[&](int d){auto at=std::find(menuActions.begin(),menuActions.end(),unsigned(m.selection()));assert(at!=menuActions.end());auto index=unsigned(at-menuActions.begin());m.select(menuActions[(index+(d<0?menuActions.size()-1:1))%menuActions.size()]);};
     p.rows.push_back(std::move(r));
   }
   return p;
 });
 m.open(true);car.update(1,alpha3CardIndex);
 m.select(menuSettings);SDL_Event e{};e.type=SDL_EVENT_KEY_DOWN;e.key.scancode=SDL_SCANCODE_RIGHT;
 for(unsigned expected:{menuControllers,menuStartup,menuStart,menuQuit,menuTraining,menuSettings}){o.event(e,m);assert(m.selection()==int(expected));}
 e={};e.type=SDL_EVENT_GAMEPAD_BUTTON_DOWN;e.gbutton.button=SDL_GAMEPAD_BUTTON_DPAD_RIGHT;o.event(e,m);o.event(e,m);assert(m.selection()==menuStartup);
 for(auto sz:{std::array{1920,1080},std::array{1280,720},std::array{2560,1080},std::array{1440,1080}}){
  float f=std::min(sz[0]/1920.f,sz[1]/1080.f);
  for(auto& b:carouselFooter)for(int dir:{-1,0,1})assert(car.hit(sz[0]/2.f+f*(b.center+dir*b.width/2),sz[1]/2.f+455*f,sz[0],sz[1])==int(b.id));
 }
 car.draw(o,m.selection(),{},true,true,true,true,true,true,true);assert(SDL_RenderPresent(r));assert(SDL_SavePNG(surface,(prefs/"start-root.png").string().c_str()));
 e.gbutton.button=SDL_GAMEPAD_BUTTON_SOUTH;o.event(e,m);assert(m.page()=="startup"&&m.hit(115,488)==0&&m.hit(115,560)==1);
 for(bool f:{false,true})for(bool video:{true,false}){
   if(s.fullscreen.value_or(false)!=f||!s.fullscreen){m.select(0);m.key(Key::Right);if(s.fullscreen!=f)m.key(Key::Left);}
   if(s.intro!=video){m.select(1);o.event(e,m);}
   auto loaded=CollectionStartup::read(prefs);assert(loaded.intro==video&&loaded.fullscreen==f);
   assert((loaded.flags(false)&SDL_WINDOW_FULLSCREEN)==0);
   SDL_Window* w=SDL_CreateWindow("X4",800,600,loaded.flags(true));assert(w);SDL_SyncWindow(w);assert(bool(SDL_GetWindowFlags(w)&SDL_WINDOW_FULLSCREEN)==f);SDL_DestroyWindow(w);
   using T=StartupTimeline;using S=StartupStage;
   StartupSequence seq(r,argv[1],loaded.intro);auto&t=seq.timeline();
   assert(t.stage()==S::Disclaimer);t.advance(T::duration(S::Disclaimer));assert(t.stage()==S::Credits);
   t.advance(T::duration(S::Credits));if(video){assert(t.stage()==S::FanIntro);t.advance(50*T::second);assert(t.stage()==S::FanIntro);t.movieFinished();}
   assert(t.stage()==S::Anthology);t.advance(T::duration(S::Anthology));assert(t.stage()==S::Selector);
   T fast(video);fast.skip();fast.skip();assert(fast.stage()==(video?S::FanIntro:S::Anthology));
   std::cout<<"PASS cold start fullscreen="<<f<<" video="<<video<<" driver="<<SDL_GetCurrentVideoDriver()<<"\n";
 }
 SDL_SetRenderDrawColor(r,0,0,0,255);SDL_RenderClear(r);o.draw(m);assert(SDL_RenderPresent(r));assert(SDL_SavePNG(surface,(prefs/"start-menu.png").string().c_str()));
 m.key(Key::Back);assert(m.page()=="root"&&m.selection()==menuStartup);
 std::ofstream(store)<<std::string(130,'x');auto bad=CollectionStartup::read(prefs);assert(!bad.fullscreen&&bad.intro);
 auto previous=s.encode();Menu deny([&](auto){return s.page(m,store);});deny.open(true);deny.key(Key::Accept);assert(s.encode()==previous);
 std::cout<<"PASS 60 footer hit checks, controller, keyboard, invalid file, failed write, back\n";
 }
 SDL_DestroyRenderer(r);SDL_DestroySurface(surface);SDL_Quit();
}
