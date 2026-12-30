#define SDL_MAIN_HANDLED
#include "intro_reader.h"
#include "startup_sequence.h"
#include "handheld_video.h"
#include "build_version.h"
#include <cassert>
#include <cstdio>
#include <iostream>
#include <vector>
using namespace alpha;
int main(int argc,char**argv){
 assert(argc==2 || argc==3);
 assert(SDL_Init(SDL_INIT_VIDEO|SDL_INIT_GAMEPAD|SDL_INIT_AUDIO));
 SDL_Window* w=SDL_CreateWindow(shell::title,960,540,SDL_WINDOW_RESIZABLE);assert(w);
 auto* r=SDL_CreateRenderer(w,"software");assert(r);
 auto goodTitle=[&](){assert(std::string(SDL_GetWindowTitle(w))=="Street Fighter Alpha Anthology v1.3");};
 goodTitle();
 for(SDL_Scancode code:{SDL_SCANCODE_RETURN,SDL_SCANCODE_KP_ENTER}){
  for(auto mod:{SDL_KMOD_LALT,SDL_KMOD_RALT}){
   shell::FullscreenShortcut f;int changes=0;
   auto toggle=[&]{++changes;assert(SDL_SetWindowFullscreen(w,changes==1));SDL_SyncWindow(w);goodTitle();};
   SDL_Event e{};e.type=SDL_EVENT_KEY_DOWN;e.key.scancode=code;
   assert(!f.handle(e,toggle));
   for(int n=1;n<=2;n++){
    e.type=SDL_EVENT_KEY_DOWN;e.key.mod=mod;e.key.repeat=false;
    assert(f.handle(e,toggle));assert(changes==n);assert(bool(SDL_GetWindowFlags(w)&SDL_WINDOW_FULLSCREEN)==(n==1));
    e.key.repeat=true;assert(f.handle(e,toggle));assert(changes==n);
    e.type=SDL_EVENT_KEY_UP;e.key.mod=0;assert(f.handle(e,toggle));
   }
  }
 }
 std::cout<<"PASS 8 switches, left/right Alt, main/keypad, repeat and release, stable title\n";
 {
  StartupSequence seq(r,argv[1],true);
  seq.timeline().skip();seq.timeline().skip();
  for(int n=0;n<2;n++){
   SDL_Event e{};e.type=SDL_EVENT_KEY_DOWN;e.key.scancode=SDL_SCANCODE_RETURN;e.key.mod=SDL_KMOD_LALT;seq.introEvent(e);
   assert(seq.liveFullscreen()==(n==0));assert(seq.timeline().stage()==StartupStage::FanIntro);
   e.type=SDL_EVENT_KEY_UP;seq.introEvent(e);
  }
  SDL_Event e{};e.type=SDL_EVENT_KEY_DOWN;e.key.scancode=SDL_SCANCODE_RETURN;seq.introEvent(e);
  assert(seq.timeline().stage()==StartupStage::Anthology);
 }
 std::cout<<"PASS Alt+Enter during movie does not skip, plain Enter skips\n";
 int count=0;
 for(auto p:{gbaAlpha3,gbcAlpha,snesAlpha2})for(unsigned i=0;i<65;i++){
  DisplayPrefs d;d.flags=i&31;d.configured=i!=64;d.fill=i>=32&&i!=64;
  auto c=portableConfig(p,gameLayout(p,1920,1080,d),"runtime","prefs",false,d);
  for(auto s:{"input_enable_hotkey = \"alt\"\n","input_toggle_fullscreen = \"enter\"\n","video_window_width = 1440\n","video_window_height = 810\n","video_window_show_decorations = true\n"}){
   assert(c.find(s)!=std::string::npos && c.find(s)==c.rfind(s));
  }
  assert(c.find("input_enable_hotkey = \"nul\"")==c.npos&&c.find("input_toggle_fullscreen = \"nul\"")==c.npos);
  count++;
 }
 std::cout<<"PASS "<<count<<" handheld keyboard and fullscreen configuration checks"<<std::endl;
 if(argc==3){
  int i=0;
  intro::Frames movie;movie.open(r,1920,1080);
  std::vector<Uint8> b(1920*1080*3/2);
  while(size_t len=fread(b.data(),1,b.size(),stdin)){
   assert(len==b.size());movie.present(b.data(),b.size());
   if(i==105||i==320||i==550||i==795){
    auto surface=SDL_RenderReadPixels(r,nullptr);assert(surface);
    assert(SDL_SavePNG(surface,(std::filesystem::path(argv[2])/("intro-"+std::to_string(i)+".png")).string().c_str()));SDL_DestroySurface(surface);
   }
   if(i==251||i==462){assert(SDL_SetWindowFullscreen(w,i==251));SDL_SyncWindow(w);goodTitle();}
   i++;
  }
  assert(i==888);std::cout<<"PASS "<<i<<" SDL presentations, with mode switches during playback"<<std::endl;
 }
 SDL_DestroyRenderer(r);SDL_DestroyWindow(w);SDL_Quit();
}
