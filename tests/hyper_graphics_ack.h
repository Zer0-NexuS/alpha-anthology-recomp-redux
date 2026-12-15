// Private graphics-only observer. Never included by a player source.
// HyperAudio::Command reads guest data, updates host mixer state, then sets
// soundRam[15]=FF. Keep that identical guest-device acknowledgement while
// excluding host mixing from this graphics/camera diagnostic. Production audio
// code, guest instructions, guest clocks and native graphics stay unchanged.
#pragma once
#include "../src/native_game.h"
inline void hyperGraphicsAudioAck(alpha::NativeGame& game){
    if(!game.data().hyper)throw std::runtime_error("Graphics-only HYPER probe requires HYPER");
    auto&m=game.machine();const auto previous=m.resourceWrite;
    m.resourceWrite=[&m,previous](uint32_t at,uint16_t value,uint16_t mask){
        if(at==0x61801e&&(mask&0xff)&&(value&0xff)!=0xff){m.soundRam[15]=0xff;return true;}
        return previous?previous(at,value,mask):false;
    };
}
