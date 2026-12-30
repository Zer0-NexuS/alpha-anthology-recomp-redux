#pragma once
#include "../display_prefs.h"
#include "../presentation_options.h"
#include "../../third_party/RecompHostKit/include/recomp_hostkit/menu.hpp"

namespace alpha::publicity {
// One options model for the selector and child player. Both persist the same
// per-game file, so choosing a filter before launch reaches the GPU player.
inline rhk::ui::Page optionsPage(bool video,PresentationOptions& options,std::function<void()> applyAndSave,std::function<void(std::string)> notice,bool* fps=nullptr, DisplayPrefs* display=nullptr,rhk::ui::Menu* menu=nullptr){
    using namespace rhk::ui;
    auto choice=[&](std::string id,std::string label,std::function<std::string()> value,std::function<void(int)> change){
        Row r;r.id=std::move(id);r.label=std::move(label);r.kind=Kind::Choice;r.value=std::move(value);
        r.adjust=[&options,applyAndSave,notice,change](int direction){auto before=options;try{change(direction);applyAndSave();}catch(const std::exception&e){options=before;try{applyAndSave();}catch(...){}notice(e.what());}};
        r.activate=[adjust=r.adjust]{adjust(1);};return r;
    };
    Page p;
    if(video){
        p.title="VIDEO OPTIONS";p.description="CAPCOM POWER SYSTEM CHANGER / 59.6294 HZ";
        p.rows.push_back(choice("aspect","SCREEN SIZE",[&options]{return options.original?"4:3":"16:9";},[&options,display](int){if(display)display->clearFill();options.original=!options.original;if(!options.original)options.integerPixels=false;}));
        if(display&&menu)p.rows.push_back(DisplayPrefs::link(*menu,"publicity-filters"));
        else p.rows.push_back(choice("filter","FILTER",[&options]{return videoFilterNames[unsigned(options.filter)];},[&options](int d){options.filter=VideoFilter((unsigned(options.filter)+(d<0?4:1))%5);}));
        p.rows.push_back(choice("scanlines","CRT INTENSITY",[&options]{return std::to_string(options.scanlines)+"%";},[&options](int d){options.scanlines=std::clamp(int(options.scanlines)+(d<0?-5:5),0,100);}));
        auto integer=choice("integer","INTEGER PIXELS",[&options]{return options.integerPixels?"ON":"OFF";},[&options,display](int){if(display)display->clearFill();options.integerPixels=!options.integerPixels;});integer.enabled=[&options]{return options.original;};p.rows.push_back(std::move(integer));
        p.rows.push_back(choice("fullscreen","FULLSCREEN",[&options]{return options.fullscreen?"ON":"OFF";},[&options](int){options.fullscreen=!options.fullscreen;}));
        p.rows.push_back(choice("vsync","VSYNC",[&options]{return options.vsync?"ON":"OFF";},[&options](int){options.vsync=!options.vsync;}));
        if(fps)p.rows.push_back(choice("fps","FPS COUNTER / F10",[fps]{return*fps?"ON":"OFF";},[fps](int){*fps=!*fps;}));
        p.rows.push_back(choice("bezel","BEZEL ART",[&options]{return options.bezel?"ON":"OFF";},[&options](int){options.bezel=!options.bezel;}));
        DisplayPrefs::guard(p.rows.back(),options.original&&(!display||!display->fill));
    }else{
        p.title="AUDIO OPTIONS";p.description="CAPCOM POWER SYSTEM CHANGER";
        p.rows.push_back(choice("volume","MASTER VOLUME",[&options]{return std::to_string(options.volume)+"%";},[&options](int d){options.volume=std::clamp(int(options.volume)+(d<0?-5:5),0,100);}));
        p.rows.push_back(choice("mute","MUTE AUDIO",[&options]{return options.muted?"ON":"OFF";},[&options](int){options.muted=!options.muted;}));
        p.rows.push_back(choice("mono","MONO AUDIO",[&options]{return options.mono?"ON":"OFF";},[&options](int){options.mono=!options.mono;}));
    }
    return p;
}
}
