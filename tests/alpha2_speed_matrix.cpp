#include "../src/native_game.h"
#include <sodium.h>
#include <array>
#include <iostream>
#include <stdexcept>

namespace {
struct SpeedChoice {const char* label; unsigned option,pad,profile;};
constexpr std::array choices{
    SpeedChoice{"normal",0,0,0}, SpeedChoice{"turbo-1",1,0,6}, SpeedChoice{"turbo-2",2,0,8},
    SpeedChoice{"free-1-normal",3,2,0}, SpeedChoice{"free-1-turbo",3,1,6},
    SpeedChoice{"free-2-normal",4,2,6}, SpeedChoice{"free-2-turbo",4,1,8},
};

template<class Options> Options speed(Options options,unsigned setting){options.values[3]=setting;return options;}

void replay(const std::shared_ptr<alpha::Assets>& assets, const SpeedChoice& choice) {
    alpha::NativeGame game(assets);
    if (assets->gold) game.goldOptions(speed(game.goldOptions(),choice.option));
    else if (assets->alpha2) game.alpha2Options(speed(game.alpha2Options(),choice.option));
    else game.zero2alphaOptions(speed(game.zero2alphaOptions(),choice.option));
    auto& m=game.machine();
    m.drawing=false;
    unsigned combatFields=0, timerChanges=0, clock=0, observedProfile=0;
    for(unsigned field=0;field<4400&&combatFields<360;++field){
        unsigned pad=0;
        if(field>=360&&field<363)pad=0x400;
        for(unsigned press:{430u,600u,630u,700u,950u,1150u}){
            if(field>=press&&field<press+3)pad=0x10;
        }
        if(field>=650&&field<654)pad=choice.pad;
        game.step({pad,0});
        if(m.Read16(0xff8000)!=2||m.Read16(0xff8004)!=4||m.Read16(0xff8008)!=4||
           !m.Read16(0xff8450)||!m.Read16(0xff8850))continue;
        const unsigned now=m.Read8(0xff8108);
        if(!now)continue;
        const auto nativeSpeed=m.Read8(0xff8117);
        if(nativeSpeed!=choice.profile){
            std::cerr<<assets->key()<<' '<<choice.label<<" expected profile "<<choice.profile<<" got "
                     <<unsigned(nativeSpeed)<<" option "<<unsigned(m.Read8(0xff80a2))<<" Free choice "
                     <<unsigned(m.Read8(0xff80cd))<<" field "<<field<<'\n';
            throw std::runtime_error("Wrong battle speed profile");
        }
        observedProfile=nativeSpeed;
        if(combatFields&&now!=clock)++timerChanges;
        clock=now;
        ++combatFields;
    }
    if(combatFields!=360||m.cpu.interpreted||m.soundCpu.interpreted)
        throw std::runtime_error("Speed replay missed early live combat or used an interpreter");
    std::cout<<"SPEED "<<assets->key()<<' '<<choice.label<<' '<<observedProfile<<' '<<combatFields<<' '
             <<timerChanges<<'\n';
}
}

int main(int argc,char** argv) try {
    if(argc!=2||sodium_init()<0)throw std::runtime_error("Expected an installed Alpha 2 game data directory");
    const auto assets=std::make_shared<alpha::Assets>(argv[1]);
    if(!assets->alpha2Family())throw std::runtime_error("Expected an Alpha 2 family edition");
    for(const auto& choice:choices)replay(assets,choice);
} catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
