#pragma once
#include "menu_brand.h"
#include "window_shortcut.h"
#include <optional>
#include "startup_timeline.h"
#include "startup_movie.h"
#include <fstream>
#include "../third_party/RecompHostKit/include/recomp_hostkit/overlay_sdl.hpp"
#include <algorithm>
#include <array>
#include <cstdint>
#include <set>
#include <utility>

namespace alpha {
class StartupSequence {
    shell::FullscreenShortcut shortcut_;
    std::optional<bool> liveFullscreen_;
    void switchDisplay(){
        if(auto* window=SDL_GetRenderWindow(renderer_)){
            bool next=!liveFullscreen_.value_or((SDL_GetWindowFlags(window)&SDL_WINDOW_FULLSCREEN)!=0);
            if(SDL_SetWindowFullscreen(window,next))liveFullscreen_=next;
        }
    }
    SDL_Renderer* renderer_;
    MenuBrand anthology_;
    std::filesystem::path menu_;
    std::unique_ptr<StartupMovie> movie_;
    rhk::ui::SdlOverlay painter_;
    StartupTimeline timeline_;
    std::set<SDL_Scancode> heldKeys_;
    std::set<std::pair<SDL_JoystickID,Uint8>> heldButtons_;
    std::vector<SDL_Gamepad*> controllers_;
    bool heldMouse_=false;

    void openController(SDL_JoystickID id){
        for(auto* pad:controllers_)if(SDL_GetGamepadID(pad)==id)return;
        if(auto* pad=SDL_OpenGamepad(id))controllers_.push_back(pad);
    }

    static bool controlEvent(Uint32 type){
        return type==SDL_EVENT_KEY_DOWN||type==SDL_EVENT_KEY_UP||type==SDL_EVENT_TEXT_INPUT||
            type==SDL_EVENT_GAMEPAD_BUTTON_DOWN||type==SDL_EVENT_GAMEPAD_BUTTON_UP||
            type==SDL_EVENT_GAMEPAD_AXIS_MOTION||type==SDL_EVENT_MOUSE_BUTTON_DOWN||
            type==SDL_EVENT_MOUSE_BUTTON_UP||type==SDL_EVENT_MOUSE_WHEEL||type==SDL_EVENT_MOUSE_MOTION;
    }
    void released(const SDL_Event& e){
        if(e.type==SDL_EVENT_KEY_UP)heldKeys_.erase(e.key.scancode);
        if(e.type==SDL_EVENT_GAMEPAD_BUTTON_UP)heldButtons_.erase({e.gbutton.which,e.gbutton.button});
        if(e.type==SDL_EVENT_GAMEPAD_REMOVED)for(auto i=heldButtons_.begin();i!=heldButtons_.end();)i=i->first==e.gdevice.which?heldButtons_.erase(i):std::next(i);
        if(e.type==SDL_EVENT_MOUSE_BUTTON_UP&&e.button.button==SDL_BUTTON_LEFT)heldMouse_=false;
        if(e.type==SDL_EVENT_WINDOW_FOCUS_LOST){heldKeys_.clear();heldButtons_.clear();heldMouse_=false;}
    }
    bool held()const{return !heldKeys_.empty()||!heldButtons_.empty()||heldMouse_;}
    static Uint32 color(Uint32 rgb,float opacity){return (Uint32(std::clamp(opacity,0.f,1.f)*255+.5f)<<24)|(rgb&0xffffff);}
    static void centre(rhk::ui::SdlOverlay& p,std::string_view text,float x,float y,Uint32 tint,bool small=false){
        p.text(text,x-p.text_width(text,small)/2,y,tint,small);
    }
    void logo(const MenuBrand& image,float width,float height,float centreY,float opacity){
        int w=0,h=0;SDL_GetRenderOutputSize(renderer_,&w,&h);const float factor=std::min(w/1920.f,h/1080.f);
        const auto b=image.visibleBounds();const float fit=std::min(width/b.w,height/b.h);
        float tw=0,th=0;SDL_GetTextureSize(image.texture(),&tw,&th);
        SDL_FRect destination{w*.5f-(b.x+b.w*.5f)*fit*factor,(h*.5f+(centreY-540)*factor)-(b.y+b.h*.5f)*fit*factor,tw*fit*factor,th*fit*factor};
        SDL_SetTextureAlphaMod(image.texture(),Uint8(opacity*255+.5f));
        if(!SDL_RenderTexture(renderer_,image.texture(),nullptr,&destination))throw std::runtime_error(SDL_GetError());
        SDL_SetTextureAlphaMod(image.texture(),255);
    }
public:
    StartupSequence(SDL_Renderer* renderer,const std::filesystem::path& menu,bool video=true):renderer_(renderer),anthology_(renderer,menu),menu_(menu),painter_(renderer),timeline_(video){
        int count=0;auto* ids=SDL_GetGamepads(&count);for(int n=0;n<count;++n)openController(ids[n]);SDL_free(ids);
    }
    ~StartupSequence(){for(auto* pad:controllers_)SDL_CloseGamepad(pad);}
    StartupTimeline& timeline(){return timeline_;}
    const StartupTimeline& timeline()const{return timeline_;}
    std::optional<bool> liveFullscreen()const{return liveFullscreen_;}
    bool introEvent(const SDL_Event& e){
        if(shortcut_.handle(e,[this]{switchDisplay();}))return true;
        if(e.type==SDL_EVENT_GAMEPAD_ADDED)openController(e.gdevice.which);
        released(e);
        bool skip=false;
        if(e.type==SDL_EVENT_KEY_DOWN&&!e.key.repeat&&(e.key.scancode==SDL_SCANCODE_RETURN||e.key.scancode==SDL_SCANCODE_KP_ENTER||e.key.scancode==SDL_SCANCODE_SPACE||e.key.scancode==SDL_SCANCODE_ESCAPE))
            skip=heldKeys_.insert(e.key.scancode).second;
        if(e.type==SDL_EVENT_GAMEPAD_BUTTON_DOWN&&(e.gbutton.button==SDL_GAMEPAD_BUTTON_SOUTH||e.gbutton.button==SDL_GAMEPAD_BUTTON_EAST||e.gbutton.button==SDL_GAMEPAD_BUTTON_START))
            skip=heldButtons_.insert({e.gbutton.which,e.gbutton.button}).second;
        if(e.type==SDL_EVENT_MOUSE_BUTTON_DOWN&&e.button.button==SDL_BUTTON_LEFT&&!heldMouse_){heldMouse_=true;skip=true;}
        if(skip)timeline_.skip();
        return controlEvent(e.type);
    }
    bool selectorEvent(const SDL_Event& e){
        const bool blocked=!timeline_.ready()||held();released(e);
        return blocked&&controlEvent(e.type);
    }
    void drawIntro(){
        SDL_SetRenderDrawColor(renderer_,0,0,0,255);SDL_RenderClear(renderer_);
        const auto stage=timeline_.stage();const float opacity=timeline_.opacity();
        if(stage==StartupStage::Anthology)logo(anthology_,1430,790,505,opacity);
        painter_.canvas([&](auto& p){const auto extent=p.extent();const float cx=extent.w*.5f,top=(extent.h-1080)*.5f;
            if(stage==StartupStage::Disclaimer){
                p.rect(cx-655,top+290,1310,2,color(0xffad39,opacity));
                centre(p,"FAN PROJECT DISCLAIMER",cx,top+218,color(0xffbd50,opacity));
                constexpr std::array lines{
                    "Ultimate Street Fighter Alpha Anthology is an unofficial, non-commercial fan project.",
                    "It is not affiliated with, endorsed by, or sponsored by CAPCOM.",
                    "Street Fighter and CAPCOM belong to their respective owners.",
                    "Original game files are required and are not included."};
                for(unsigned n=0;n<lines.size();++n)centre(p,lines[n],cx,top+394+n*65,color(0xeae9ef,opacity),true);
                p.rect(cx-655,top+720,1310,2,color(0xffad39,opacity));
            }
            if(stage==StartupStage::Credits){
                p.rect(cx-655,top+290,1310,2,color(0xffad39,opacity));
                centre(p,"ORIGINAL INTRO CREDITS",cx,top+218,color(0xffbd50,opacity));
                constexpr std::array lines{
                    "Original Street Fighter Alpha intro artwork and storyboard",
                    "for Street Fighter Alpha: Warriors' Dreams (1995)",
                    "by Naoto Kuroshima a.k.a. Bengus.",
                    "Music by Team \"Oyaji.\""};
                for(unsigned n=0;n<lines.size();++n)centre(p,lines[n],cx,top+360+n*65,color(0xeae9ef,opacity),true);
                centre(p,"The following is a fan recreation.",cx,top+655,color(0xeae9ef,opacity),true);
                p.rect(cx-655,top+720,1310,2,color(0xffad39,opacity));
            }
            centre(p,"ENTER / A TO SKIP",cx,top+987,color(0x9699a7,opacity),true);
        });
    }
    void drawSelectorFade(){
        if(timeline_.ready())return;
        painter_.canvas([&](auto& p){auto size=p.extent();p.rect(0,0,size.w,size.h,color(0,timeline_.opacity()));});
    }
    bool run(){
        auto previous=SDL_GetTicksNS();
        while(timeline_.intro()){
            auto now=SDL_GetTicksNS();timeline_.advance(now-previous);previous=now;
            SDL_Event event;while(SDL_PollEvent(&event)){if(event.type==SDL_EVENT_QUIT){movie_.reset();return false;}introEvent(event);}
            // The selector starts its own fade only after initialization.
            if(!timeline_.intro())break;
            if(timeline_.stage()==StartupStage::FanIntro){
                try{
                    if(!movie_){
                        SDL_SetRenderDrawColor(renderer_,0,0,0,255);SDL_RenderClear(renderer_);
                        if(!SDL_RenderPresent(renderer_))throw std::runtime_error(SDL_GetError());
                        movie_=StartupMovie::open(renderer_,menu_/"SFAA-Intro.mp4");
                    }
                    if(movie_->tick()){movie_.reset();timeline_.movieFinished();previous=SDL_GetTicksNS();}
                    else{SDL_Delay(1);continue;}
                }catch(const std::exception& error){
                    movie_.reset();
                    try{const auto logs=menu_.parent_path().parent_path()/"logs";std::error_code ignored;std::filesystem::create_directories(logs,ignored);std::ofstream(logs/"Startup_Intro.log",std::ios::app)<<error.what()<<'\n';}catch(...){}
                    timeline_.movieFinished();previous=SDL_GetTicksNS();
                }
            }else if(movie_){movie_.reset();previous=SDL_GetTicksNS();}
            drawIntro();if(!SDL_RenderPresent(renderer_))throw std::runtime_error(SDL_GetError());SDL_Delay(1);
        }
        return true;
    }
};
}
