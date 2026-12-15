#include "max_audio_output.h"
#include <psprecomp/hle.h>
#include <algorithm>
#include <stdexcept>

namespace alpha {
namespace {
[[noreturn]] void failed(){throw std::runtime_error(SDL_GetError());}
int16_t scaled(int16_t sample,unsigned volume){return int16_t(std::clamp<int64_t>(int64_t(sample)*volume/0x8000,-32768,32767));}
}
MaxAudioOutput::MaxAudioOutput(bool openDevice){
    SDL_AudioSpec source{SDL_AUDIO_S16,2,44100},target=source;
    if(openDevice){
        device_=SDL_OpenAudioDevice(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK,&source);
        if(!device_)failed();
        if(!SDL_GetAudioDeviceFormat(device_,&target,nullptr)){SDL_CloseAudioDevice(device_);device_=0;failed();}
    }
    try{
        for(auto &s:streams_){
            s=SDL_CreateAudioStream(&source,&target);if(!s)failed();
            if(device_&&!SDL_BindAudioStream(device_,s))failed();
        }
    }catch(...){for(auto s:streams_)SDL_DestroyAudioStream(s);if(device_)SDL_CloseAudioDevice(device_);throw;}
}
MaxAudioOutput::~MaxAudioOutput(){detach();for(auto s:streams_)SDL_DestroyAudioStream(s);if(device_)SDL_CloseAudioDevice(device_);}
void MaxAudioOutput::attach(){psp_audio_set_output(output,queued,this);attached_=true;}
void MaxAudioOutput::detach(){if(attached_){psp_audio_set_output(nullptr,nullptr,nullptr);attached_=false;}}
void MaxAudioOutput::pause(bool value){if(device_&&!(value?SDL_PauseAudioDevice(device_):SDL_ResumeAudioDevice(device_)))failed();}
void MaxAudioOutput::gain(unsigned percent){if(percent>100)throw std::invalid_argument("Invalid audio volume");for(auto s:streams_)if(!SDL_SetAudioStreamGain(s,float(percent)/100))failed();}
void MaxAudioOutput::clear(){for(auto s:streams_)if(!SDL_ClearAudioStream(s))failed();}
void MaxAudioOutput::output(unsigned channel,const int16_t *samples,unsigned frames,unsigned format,unsigned left,unsigned right,void *context)noexcept{
    auto &self=*static_cast<MaxAudioOutput *>(context);
    try{self.push(channel,samples,frames,format,left,right);}catch(const std::exception &e){self.error_=e.what();}
}
uint32_t MaxAudioOutput::queued(unsigned channel,void *context)noexcept{
    auto &self=*static_cast<MaxAudioOutput *>(context);
    if(channel>=self.streams_.size())return 0;
    int bytes=SDL_GetAudioStreamQueued(self.streams_[channel]);
    if(bytes<0){self.error_=SDL_GetError();return 0;}return uint32_t(bytes)/4;
}
void MaxAudioOutput::push(unsigned channel,const int16_t *samples,unsigned frames,unsigned format,unsigned left,unsigned right){
    if(channel>=streams_.size()||!samples||frames>65536||(format!=0&&format!=0x10)||left>65535||right>65535)throw std::invalid_argument("Invalid native audio block");
    stereo_.resize(size_t(frames)*2);
    for(unsigned i=0;i<frames;++i){
        stereo_[2*i]=scaled(samples[i*(format==0x10?1:2)],left);
        stereo_[2*i+1]=scaled(samples[i*(format==0x10?1:2)+(format==0x10?0:1)],right);
        if(mono_)stereo_[2*i]=stereo_[2*i+1]=int16_t((int(stereo_[2*i])+stereo_[2*i+1])/2);
        nonzero_+=(stereo_[2*i]!=0)+(stereo_[2*i+1]!=0);
    }
    if(!SDL_PutAudioStreamData(streams_[channel],stereo_.data(),int(stereo_.size()*sizeof(int16_t))))failed();
    ++blocks_;frames_+=frames;
}
}
