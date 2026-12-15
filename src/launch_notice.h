#pragma once
#include "native_language.h"
#include "../third_party/RecompHostKit/include/recomp_hostkit/overlay_sdl.hpp"
#include <algorithm>
#include <set>
#include <utility>
#include <vector>

namespace alpha {
// Uses the Anthology disclaimer's canvas, typography, gold rules and fades.
// Runs before game preparation or the native game/audio worker is started.
class LanguageSaveNotice {
    SDL_Renderer* renderer_;
    rhk::ui::SdlOverlay painter_;
    GameLanguage language_;
    std::string platform_;
    std::uint64_t elapsed_=0,exitElapsed_=0;
    bool leaving_=false,quit_=false;
    float exitOpacity_=1.f;
    std::set<SDL_Scancode> keys_;
    std::set<std::pair<SDL_JoystickID,Uint8>> buttons_;
    std::vector<SDL_Gamepad*> pads_;
    bool mouse_=false;
    void open(SDL_JoystickID id){for(auto* p:pads_)if(SDL_GetGamepadID(p)==id)return;if(auto* p=SDL_OpenGamepad(id))pads_.push_back(p);}
    static Uint32 tint(Uint32 rgb,float a){return (Uint32(std::clamp(a,0.f,1.f)*255+.5f)<<24)|(rgb&0xffffff);}
public:
    static constexpr std::uint64_t fade=350000000,hold=5000000000;
    LanguageSaveNotice(SDL_Renderer* renderer,GameLanguage language,std::string platform):renderer_(renderer),painter_(renderer),language_(language),platform_(std::move(platform)){
        int n=0;auto* ids=SDL_GetGamepads(&n);for(int i=0;i<n;++i)open(ids[i]);SDL_free(ids);
    }
    ~LanguageSaveNotice(){for(auto* p:pads_)SDL_CloseGamepad(p);}
    void advance(std::uint64_t ns){
        if(leaving_){exitElapsed_=std::min(fade,exitElapsed_+std::min(ns,fade));return;}
        auto step=std::min(ns,fade+hold-elapsed_);elapsed_+=step;
        if(elapsed_==fade+hold){leaving_=true;advance(ns-step);}
    }
    bool ready()const{return leaving_&&exitElapsed_==fade&&keys_.empty()&&buttons_.empty()&&!mouse_;}
    float opacity()const{return leaving_?exitOpacity_*(1.f-float(exitElapsed_)/fade):std::min(1.f,float(elapsed_)/fade);}
    void event(const SDL_Event& e){
        if(e.type==SDL_EVENT_QUIT)quit_=true;
        if(e.type==SDL_EVENT_GAMEPAD_ADDED)open(e.gdevice.which);
        if(e.type==SDL_EVENT_KEY_UP)keys_.erase(e.key.scancode);
        if(e.type==SDL_EVENT_GAMEPAD_BUTTON_UP)buttons_.erase({e.gbutton.which,e.gbutton.button});
        if(e.type==SDL_EVENT_GAMEPAD_REMOVED)for(auto i=buttons_.begin();i!=buttons_.end();)i=i->first==e.gdevice.which?buttons_.erase(i):std::next(i);
        if(e.type==SDL_EVENT_MOUSE_BUTTON_UP&&e.button.button==SDL_BUTTON_LEFT)mouse_=false;
        if(e.type==SDL_EVENT_WINDOW_FOCUS_LOST){keys_.clear();buttons_.clear();mouse_=false;}
        bool skip=false;
        if(e.type==SDL_EVENT_KEY_DOWN&&!e.key.repeat&&(e.key.scancode==SDL_SCANCODE_RETURN||e.key.scancode==SDL_SCANCODE_KP_ENTER||e.key.scancode==SDL_SCANCODE_SPACE||e.key.scancode==SDL_SCANCODE_ESCAPE))skip=keys_.insert(e.key.scancode).second;
        if(e.type==SDL_EVENT_GAMEPAD_BUTTON_DOWN&&(e.gbutton.button==SDL_GAMEPAD_BUTTON_SOUTH||e.gbutton.button==SDL_GAMEPAD_BUTTON_EAST||e.gbutton.button==SDL_GAMEPAD_BUTTON_START))skip=buttons_.insert({e.gbutton.which,e.gbutton.button}).second;
        if(e.type==SDL_EVENT_MOUSE_BUTTON_DOWN&&e.button.button==SDL_BUTTON_LEFT&&!mouse_){mouse_=true;skip=true;}
        if(skip&&!leaving_){exitOpacity_=opacity();leaving_=true;exitElapsed_=0;}
    }
    void draw(){
        SDL_SetRenderDrawColor(renderer_,0,0,0,255);SDL_RenderClear(renderer_);const float a=opacity();
        painter_.canvas([&](auto& p){const auto size=p.extent();const float cx=size.w*.5f,top=(size.h-1080)*.5f;
            auto centre=[&](std::string_view s,float y,Uint32 rgb,bool small=true){p.text(s,cx-p.text_width(s,small)/2,top+y,tint(rgb,a),small);};
            centre("SAVE FILE LANGUAGE",218,0xffbd50,false);
            p.rect(cx-655,top+290,1310,2,tint(0xffad39,a));
            centre(platform_,320,0x9699a7);
            centre(std::string(languageLabel(language_))+" SELECTED",394,0xffbd50);
            centre("English and Japanese keep separate save files and VMUs.",459,0xeae9ef);
            centre(std::string("Only your ")+languageLabel(language_)+" progress and VMU assignments will load.",524,0xeae9ef);
            centre("Switching languages opens that language's separate progress.",589,0xeae9ef);
            centre("Return to Game Select to change the language.",654,0xeae9ef);
            p.rect(cx-655,top+720,1310,2,tint(0xffad39,a));
            centre("ENTER / A TO CONTINUE",987,0x9699a7);
        });
    }
    bool run(){auto previous=SDL_GetTicksNS();while(!ready()&&!quit_){
        auto now=SDL_GetTicksNS();advance(now-previous);previous=now;
        SDL_Event e;while(SDL_PollEvent(&e))event(e);if(quit_)break;
        draw();if(!SDL_RenderPresent(renderer_))throw std::runtime_error(SDL_GetError());SDL_Delay(1);
    }return !quit_;}
};
}
