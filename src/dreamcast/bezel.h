#pragma once
#include "../bezel_art.h"
#include <recomp_hostkit/input.hpp>
#include <recomp_hostkit/menu.hpp>
#include <fstream>
#include <string>
namespace alpha::dreamcast {
// Keep existing Dreamcast preferences readable in earlier players. Those
// builds serialized an unused default in the shared video struct, so only
// a deliberate selection in this player overrides the collection default.
class Bezel {
    std::filesystem::path path_;
    bool enabled_;
    BezelArt art_;
public:
    Bezel(const std::filesystem::path& preferences,bool initial):
        path_(preferences/"dreamcast-bezel.ini"),enabled_(initial){
        std::ifstream f(path_,std::ios::binary|std::ios::ate);
        if(f && f.tellg()>0 && f.tellg()<=8){
            f.seekg(0);
            std::string v;
            if(f>>v && (v=="on" || v=="off"))enabled_=v=="on";
        }
    }
    bool visible(const rhk::ui::Menu& menu)const{return enabled_ && !menu.active();}
    void draw(SDL_Renderer* r,int w,int h,Viewport view,const rhk::ui::Menu& menu){
        if(visible(menu))art_.draw(r,w,h,view);
    }
    rhk::ui::Row option(rhk::ui::Menu& menu){
        rhk::ui::Row r;
        r.id="bezel";r.label="BEZEL ART";r.kind=rhk::ui::Kind::Toggle;
        r.value=[this]{return enabled_?"ON":"OFF";};
        r.activate=[this,&menu]{
            std::string err;
            if(!rhk::ui::atomic_write(path_,enabled_?"off\n":"on\n",err)){
                menu.notice(err);return;
            }
            enabled_=!enabled_;
        };
        r.adjust=[fn=r.activate](int){fn();};
        return r;
    }
};
}
