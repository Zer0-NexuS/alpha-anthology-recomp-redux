#pragma once
#include "video_filters.h"
#include "video_viewport.h"
#include <recomp_hostkit/menu.hpp>
#include <recomp_hostkit/input.hpp>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <array>
#include <optional>
namespace alpha {
// Flags 1..8 follow the existing GPU contract. 16 explicitly includes
// nearest when linear sampling is also requested.
struct DisplayPrefs {
    static constexpr unsigned normal=1,crt=2,sharp=4,linear=8,nearest=16;
    std::filesystem::path path;
    unsigned flags=normal;
    bool fill=false,configured=false;
    static unsigned migrate(VideoFilter f){
        constexpr unsigned bits[]{nearest,normal,linear,sharp,crt};
        return bits[unsigned(f)];
    }
    void load(std::filesystem::path base,std::string key,VideoFilter fallback){
        path=base/("display-"+key+".ini");
        flags=migrate(fallback);fill=false;configured=false;
        std::ifstream f(path,std::ios::binary|std::ios::ate);
        if(!f||f.tellg()<=0||f.tellg()>128)return;
        f.seekg(0);unsigned bits=0,stretch=0;std::string tag,extra;
        if(f>>tag>>stretch>>bits && tag=="X4DISPLAY1"&&stretch<2&&bits<32&&!(f>>extra)){
            flags=bits;fill=bool(stretch);configured=true;
        }
    }
    void set(bool nextFill,unsigned bits){
        if(bits>=32||path.empty())throw std::runtime_error("Invalid display options");
        std::string err;
        if(!rhk::ui::atomic_write(path,std::string("X4DISPLAY1 ")+(nextFill?"1 ":"0 ")+std::to_string(bits)+"\n",err))
            throw std::runtime_error(err);
        fill=nextFill;flags=bits;configured=true;
    }
    void clearFill(){if(fill)set(false,flags);}
    Viewport view(Viewport v,int w,int h,bool wide)const{
        return fill&&!wide?Viewport{0,0,double(w),double(h)}:v;
    }
    bool allowArt(bool wide)const{return !wide&&!fill;}
    static void guard(rhk::ui::Row& r,bool allowed){
        if(allowed)return;
        r.value=[](){return "OFF";};
        r.enabled=[](){return false;};
        r.help="AVAILABLE WITH THE ORIGINAL SCREEN SIZE";
        r.activate={};r.adjust={};
    }
    static rhk::ui::Row link(rhk::ui::Menu& menu,std::string id="filters"){
        rhk::ui::Row r;r.id="filter";r.label="FILL & VIDEO FILTERS";
        r.activate=[&menu,id]{menu.navigate(id);};return r;
    }
    rhk::ui::Page page(rhk::ui::Menu& menu,std::function<void()> useOriginal={},bool wide=false,bool handheld=false){
        using namespace rhk::ui;
        Page p;p.title="FILL & VIDEO FILTERS";p.description="CHOOSE ANY COMBINATION";
        constexpr std::array names{"FILL SCREEN","NORMAL 2X","CRT","BILINEAR","BILINEAR SHARP","NEAREST"};
        constexpr std::array values{0u,normal,crt,linear,sharp,nearest};
        for(size_t i=0;i<values.size();i++){
            Row r;r.id="display-"+std::to_string(i);r.label=names[i];r.kind=Kind::Toggle;
            unsigned bit=values[i];
            r.value=[this,bit,wide]{return (bit?bool(flags&bit):fill&&!wide)?"ON":"OFF";};
            if(!bit)r.help=handheld?"STRETCH THE ORIGINAL PICTURE TO THE FULL SCREEN":"STRETCH THE 4:3 PICTURE TO THE FULL SCREEN";
            r.activate=[this,bit,&menu,useOriginal,wide]{
                try{
                    if(bit)set(fill,flags^bit);
                    else{
                        const bool next=wide||!fill;
                        if(next&&useOriginal)useOriginal();
                        set(next,flags);
                    }
                    menu.clear_notice();
                }catch(const std::exception& e){menu.notice(e.what());}
            };
            r.adjust=[fn=r.activate](int){fn();};p.rows.push_back(std::move(r));
        }
        return p;
    }
};
}
