#include "controller_feedback.h"
#include <algorithm>

namespace alpha {
FeedbackState ReadFeedbackState(cps2recomp::Machine &m,bool gold,bool alpha1,bool gemfighter){
    // Gem Fighter's original source reads +40 health and +39E COM status
    // (file 7B14C..7B19C); its byte view maps the latter to +39F.
    if(gemfighter)return {m.Read16(0xFF8000)==2&&m.Read16(0xFF8004)==4&&m.Read16(0xFF8008)==4,
        {m.Read16(0xFF8440),m.Read16(0xFF8840)},
        {m.Read8(0xFF879F)==0,m.Read8(0xFF8B9F)==0}};
    // Alpha retains its original +40 health words. Its arcade +C5 COM byte
    // is +C4 in the PS2 recovery's word-swapped byte layout.
    if(alpha1)return {m.Read16(0xFF8000)==2&&m.Read16(0xFF8004)==4&&m.Read16(0xFF8008)==4,
        {m.Read16(0xFF8440),m.Read16(0xFF8840)},
        {m.Read8(0xFF84C4)==0,m.Read8(0xFF88C4)==0}};
    // Gold has Alpha 2's round state and actor layout; Alpha 3 moved the
    // human/COM selector from A4 to 124 in the recovered byte order.
    const auto computer=gold?0xFF84A4u:0xFF8524u;
    return {m.Read16(0xFF8000)==2&&m.Read16(0xFF8004)==4&&m.Read16(0xFF8008)==(gold?4:6),
            {m.Read16(0xFF8450),m.Read16(0xFF8850)},
            {m.Read8(computer)==0,m.Read8(computer+0x400)==0}};
}
void ControllerFeedback::synchronize(Uint64 now){
    std::map<SDL_JoystickID,Pulse> desired;
    for(auto &pulse:pulses){
        if(!pulse.id||pulse.until<=now){pulse={};continue;}
        auto &out=desired[pulse.id];out.id=pulse.id;out.low=std::max(out.low,pulse.low);out.high=std::max(out.high,pulse.high);out.until=std::max(out.until,pulse.until);
    }
    for(auto &[id,pulse]:sent)if(!desired.contains(id))if(auto *pad=SDL_GetGamepadFromID(id))SDL_RumbleGamepad(pad,0,0,0);
    for(auto &[id,pulse]:desired)if(!sent.contains(id)||sent[id]!=pulse)
        if(auto *pad=SDL_GetGamepadFromID(id))SDL_RumbleGamepad(pad,pulse.low,pulse.high,Uint32((pulse.until-now+999999)/1000000));
    sent=std::move(desired);
}
void ControllerFeedback::observe(const FeedbackState &state,std::array<SDL_Gamepad*,2> pads,std::array<bool,2> enabled,Uint64 now){
    for(unsigned player=0;player<2;++player){
        const auto id=pads[player]&&SDL_GamepadConnected(pads[player])?SDL_GetGamepadID(pads[player]):0;
        const bool ready=state.fighting&&state.human[player]&&enabled[player]&&id;
        if(!ready||devices[player]!=id){pulses[player]={};primed[player]=false;}
        if(ready&&primed[player]&&state.health[player]<previousHealth[player]){
            const auto damage=previousHealth[player]-state.health[player];
            const auto strength=Uint16(std::min(56000u,12000u+std::min(damage,144u)*1000u));
            pulses[player]={id,strength,Uint16(strength/2),now+120000000};
        }
        primed[player]=ready;previousHealth[player]=state.health[player];devices[player]=id;
    }
    synchronize(now);
}
void ControllerFeedback::stop(){pulses={};primed={};synchronize(0);}
}
