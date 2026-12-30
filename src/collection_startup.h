#pragma once
#include <SDL3/SDL.h>
#include <recomp_hostkit/menu.hpp>
#include <recomp_hostkit/input.hpp>
#include <filesystem>
#include <fstream>
#include <optional>
#include <string>

namespace alpha {
// Stored separately from each title's Video Options. An unconfigured window
// retains the old selector behavior when upgrading an existing installation.
struct CollectionStartup {
    std::optional<bool> fullscreen;
    bool intro=true;
    static CollectionStartup read(const std::filesystem::path& dir){
        CollectionStartup s;
        std::ifstream f(dir/"collection-startup.ini",std::ios::binary|std::ios::ate);
        if(!f||f.tellg()<1||f.tellg()>128)return s;
        f.seekg(0);
        std::string line;
        while(std::getline(f,line)){
            if(!line.empty()&&line.back()=='\r')line.pop_back();
            if(line=="fullscreen=on")s.fullscreen=true;
            if(line=="fullscreen=off")s.fullscreen=false;
            if(line=="video_intro=off")s.intro=false;
            if(line=="video_intro=on")s.intro=true;
        }
        return s;
    }
    std::string encode()const{
        std::string out;
        if(fullscreen)out=*fullscreen?"fullscreen=on\n":"fullscreen=off\n";
        out+=intro?"video_intro=on\n":"video_intro=off\n";
        return out;
    }
    SDL_WindowFlags flags(bool normal)const{
        return SDL_WINDOW_RESIZABLE | (normal && fullscreen.value_or(false)?SDL_WINDOW_FULLSCREEN:0);
    }
    rhk::ui::Page page(rhk::ui::Menu& menu,const std::filesystem::path& dir){
        using namespace rhk::ui;
        Page p;
        p.title="STARTUP";
        p.description="APPLIES NEXT TIME YOU OPEN THE COLLECTION";
        for(bool screen:{true,false}){
            Row r;
            r.kind=Kind::Toggle;
            r.id=screen?"startup-fullscreen":"video-intro";
            r.label=screen?"START IN FULLSCREEN":"VIDEO INTRO";
            r.value=[this,screen]{return (screen?fullscreen.value_or(false):intro)?"ON":"OFF";};
            r.activate=[this,screen,&menu,path=dir/"collection-startup.ini"]{
                auto next=*this;
                if(screen)next.fullscreen=!fullscreen.value_or(false);
                else next.intro=!intro;
                std::string error;
                if(!atomic_write(path,next.encode(),error)){menu.notice(error);return;}
                *this=next;
                menu.clear_notice();
            };
            r.adjust=[fn=r.activate](int){fn();};
            p.rows.push_back(std::move(r));
        }
        return p;
    }
};
}
