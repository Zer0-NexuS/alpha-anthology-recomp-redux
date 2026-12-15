#pragma once
#include <SDL3/SDL.h>
#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace alpha {
/* One stream per original PSP hardware channel; SDL mixes them on one device.
 * Attach/detach and destruction require guest CPU ownership/quiescence. */
class MaxAudioOutput {
    SDL_AudioDeviceID device_=0;
    std::array<SDL_AudioStream *,8> streams_{};
    std::vector<int16_t> stereo_;
    std::string error_;
    bool attached_=false;
    bool mono_=false;
    uint64_t blocks_=0,frames_=0,nonzero_=0;
    static void output(unsigned,const int16_t *,unsigned,unsigned,unsigned,unsigned,void *) noexcept;
    static uint32_t queued(unsigned,void *) noexcept;
    void push(unsigned,const int16_t *,unsigned,unsigned,unsigned,unsigned);
public:
    explicit MaxAudioOutput(bool device=true);
    ~MaxAudioOutput();
    MaxAudioOutput(const MaxAudioOutput &)=delete;
    MaxAudioOutput &operator=(const MaxAudioOutput &)=delete;
    void attach();
    void detach();
    void pause(bool);
    void gain(unsigned percent);
    void clear();
    void mono(bool value){mono_=value;}
    uint64_t blocks()const{return blocks_;}
    uint64_t frames()const{return frames_;}
    uint64_t nonzero()const{return nonzero_;}
    const std::string &error() const{return error_;}
    SDL_AudioStream *stream(unsigned channel)const{return streams_.at(channel);}
};
}
