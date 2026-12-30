#pragma once
#include <algorithm>
#include <cstdint>

namespace alpha {
enum class StartupStage { Disclaimer, Credits, FanIntro, Anthology, Selector };

// The movie owns its audio/video clock. Only its end event or an explicit skip
// advances that stage; wall-clock time never truncates or skips a loading movie.
class StartupTimeline {
    StartupStage stage_=StartupStage::Disclaimer;
    std::uint64_t elapsed_=0;
    bool playVideo_=true;
    void next(){
        stage_=StartupStage(unsigned(stage_)+1);
        if(stage_==StartupStage::FanIntro&&!playVideo_)stage_=StartupStage::Anthology;
        elapsed_=0;
    }
public:
    explicit StartupTimeline(bool video=true):playVideo_(video){}
    static constexpr std::uint64_t second=1000000000,fade=350000000,menuFade=650000000;
    StartupStage stage()const{return stage_;}
    static constexpr std::uint64_t duration(StartupStage s){
        if(s==StartupStage::Selector)return menuFade;
        if(s==StartupStage::FanIntro)return 0;
        return (s==StartupStage::Disclaimer?5:s==StartupStage::Credits?8:3)*second+2*fade;
    }
    bool intro()const{return stage_!=StartupStage::Selector;}
    bool ready()const{return !intro()&&elapsed_==menuFade;}
    void advance(std::uint64_t ns){
        while(ns&&stage_!=StartupStage::FanIntro){
            const auto left=duration(stage_)-elapsed_,step=std::min(ns,left);
            elapsed_+=step;ns-=step;
            if(elapsed_!=duration(stage_)||!intro())break;
            next();
        }
    }
    void skip(){if(intro())next();}
    void movieFinished(){if(stage_==StartupStage::FanIntro){stage_=StartupStage::Anthology;elapsed_=0;}}
    void beginSelector(){stage_=StartupStage::Selector;elapsed_=0;}
    float opacity()const{
        if(stage_==StartupStage::FanIntro)return 1.f;
        if(!intro())return 1.f-float(elapsed_)/menuFade;
        return std::clamp(std::min(float(elapsed_)/fade,float(duration(stage_)-elapsed_)/fade),0.f,1.f);
    }
};
}
