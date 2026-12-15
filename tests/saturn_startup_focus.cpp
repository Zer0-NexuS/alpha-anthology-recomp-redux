// Integrated regression: a queued startup focus-loss event must not pause
// native execution on its initial black frame. CPU graphics are an oracle only.
#define main alpha_saturn_original_main
#include "../src/saturn_desktop.cpp"
#undef main
#include <atomic>
static std::atomic<bool> timedOut=false;
static Uint32 SDLCALL timeout(void *,SDL_TimerID,Uint32){timedOut=true;SDL_Event event{};event.type=SDL_EVENT_QUIT;SDL_PushEvent(&event);return 0;}
int main(int argc,char **argv){
 if(argc!=3||sodium_init()<0)return 2;SDL_SetMainReady();if(!SDL_Init(SDL_INIT_VIDEO|SDL_INIT_AUDIO|SDL_INIT_GAMEPAD))return 2;
 SDL_Window *window=SDL_CreateWindow("Startup focus regression",1920,1080,0);SDL_Renderer *renderer=SDL_CreateRenderer(window,nullptr);if(!renderer)return 2;
 int result=1;
 try{Options options;options.disc=argv[1];options.preferences=argv[2];options.fast=true;options.stopCycles=50ull*478660-70980;Desktop desktop(window,renderer,options);SDL_Event stale{};stale.type=SDL_EVENT_WINDOW_FOCUS_LOST;stale.window.windowID=SDL_GetWindowID(window);SDL_PushEvent(&stale);
  auto timer=SDL_AddTimer(15000,timeout,nullptr);std::ostringstream output;auto *old=std::cout.rdbuf(output.rdbuf());desktop.run(options);std::cout.rdbuf(old);SDL_RemoveTimer(timer);auto text=output.str();auto at=text.find("\"fields\":");auto fields=at==std::string::npos?0:std::stoull(text.substr(at+9));result=(!timedOut&&fields>=50)?0:1;
  std::cout<<"{\"passed\":"<<(result?"false":"true")<<",\"queued_startup_focus_loss\":true,\"native_fields\":"<<fields<<",\"timed_out\":"<<(timedOut?"true":"false")<<",\"scope\":\"Integrated host focus policy using the developer CPU renderer, not Windows GPU acceptance\"}\n";
 }catch(const std::exception& e){std::fprintf(stderr,"%s\n",e.what());}
 SDL_DestroyRenderer(renderer);SDL_DestroyWindow(window);SDL_Quit();return result;
}
