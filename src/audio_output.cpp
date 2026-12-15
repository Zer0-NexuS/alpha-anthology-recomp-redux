#include "audio_output.h"
#include <stdexcept>

namespace alpha {
void ProcessAudioOutput(std::span<int16_t> pcm,bool mono,unsigned volume) {
    if(volume>100 || pcm.size()%2)throw std::runtime_error("Invalid audio output parameters");
    if(!mono&&volume==100)return;
    for(std::size_t n=0;n<pcm.size();n+=2){
        int32_t left=pcm[n],right=pcm[n+1];
        if(mono)left=right=(left+right)/2;
        pcm[n]=left*int32_t(volume)/100;
        pcm[n+1]=right*int32_t(volume)/100;
    }
}
}
