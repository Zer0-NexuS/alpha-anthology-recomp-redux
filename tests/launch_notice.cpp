#include "../src/launch_notice.h"
#include <filesystem>
#include <iostream>
#include <stdexcept>
static unsigned checks=0;
static void need(bool v,const char* reason){++checks;if(!v)throw std::runtime_error(reason);}
static SDL_Event key(Uint32 type,bool repeat=false){SDL_Event e{};e.type=type;e.key.scancode=SDL_SCANCODE_RETURN;e.key.repeat=repeat;return e;}
int main(int argc,char**argv)try{
 need(argc==2,"Capture directory required");need(SDL_Init(SDL_INIT_VIDEO|SDL_INIT_GAMEPAD),"SDL init");
 auto* w=SDL_CreateWindow("Production launch notice review",1920,1080,SDL_WINDOW_HIDDEN);need(w,"Window");auto* r=SDL_CreateRenderer(w,"software");need(r,"Renderer");
 std::filesystem::path out=argv[1];std::filesystem::create_directories(out);
 for(unsigned i=0;i<4;++i){
  alpha::LanguageSaveNotice n(r,i%2?alpha::GameLanguage::Japanese:alpha::GameLanguage::English,i<2?"STREET FIGHTER ZERO 3 UPPER / NAOMI":"ZERO 3 FOR MATCHING SERVICE / DREAMCAST");
  n.advance(n.fade);need(n.opacity()==1&&!n.ready(),"Full opacity before game starts");n.draw();auto* image=SDL_RenderReadPixels(r,nullptr);need(image,"Capture");
  need(SDL_SaveBMP(image,(out/(std::to_string(i)+".bmp")).string().c_str()),"Save capture");SDL_DestroySurface(image);
  n.advance(n.hold-1);need(!n.ready()&&n.opacity()==1,"Hold complete warning");n.advance(1);n.advance(n.fade);need(n.ready()&&n.opacity()==0,"Fade before preparation");
 }
 {alpha::LanguageSaveNotice n(r,alpha::GameLanguage::English,"DREAMCAST");n.advance(n.fade/2);auto a=n.opacity();n.event(key(SDL_EVENT_KEY_DOWN));need(n.opacity()==a,"Early skip must not flash");n.advance(n.fade);need(!n.ready(),"Held skip cannot leak into game");n.event(key(SDL_EVENT_KEY_DOWN,true));need(!n.ready(),"Repeat cannot release held key");n.event(key(SDL_EVENT_KEY_UP));need(n.ready(),"Release completes skip");}
 {alpha::LanguageSaveNotice n(r,alpha::GameLanguage::Japanese,"NAOMI");n.advance(n.fade);SDL_Event e{};e.type=SDL_EVENT_GAMEPAD_BUTTON_DOWN;e.gbutton.which=42;e.gbutton.button=SDL_GAMEPAD_BUTTON_SOUTH;n.event(e);n.advance(n.fade);need(!n.ready(),"Held controller skip cannot leak");e.type=SDL_EVENT_GAMEPAD_REMOVED;e.gdevice.which=42;n.event(e);need(n.ready(),"Disconnected controller cannot block startup");}
 {alpha::LanguageSaveNotice n(r,alpha::GameLanguage::English,"DREAMCAST");SDL_Event e{};e.type=SDL_EVENT_QUIT;need(SDL_PushEvent(&e),"Queue quit");need(!n.run(),"Quit before native game startup");}
 SDL_DestroyRenderer(r);SDL_DestroyWindow(w);SDL_Quit();std::cout<<"{\"passed\":true,\"checks\":"<<checks<<",\"production_ui_classes\":true,\"windows_execution\":false}\n";
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 2;}
