#include "menu_music.h"
#include <SDL3/SDL.h>

#define DR_MP3_IMPLEMENTATION
#include "../third_party/cps2recomp/third_party/dr_mp3.h"

#include <array>
#include <stdexcept>
#include <utility>

namespace alpha {
struct MenuMusic::Playback {
    struct Decoder {
        drmp3 source{};
        explicit Decoder(const std::filesystem::path &file){
#ifdef _WIN32
            const bool ready=drmp3_init_file_w(&source,file.c_str(),nullptr);
#else
            const bool ready=drmp3_init_file(&source,file.c_str(),nullptr);
#endif
            if(!ready)throw std::runtime_error("Could not open the menu music MP3");
        }
        ~Decoder(){drmp3_uninit(&source);}
    } decoder;

    std::unique_ptr<SDL_AudioStream,decltype(&SDL_DestroyAudioStream)> stream{nullptr,SDL_DestroyAudioStream};
    int gain=-1;
    bool started=false;

    explicit Playback(const std::filesystem::path &file):decoder(file){
        const auto &source=decoder.source;
        SDL_AudioSpec format{SDL_AUDIO_S16,int(source.channels),int(source.sampleRate)};
        stream.reset(SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK,&format,nullptr,nullptr));
        if(!stream)throw std::runtime_error(SDL_GetError());
    }

    void pump(unsigned volume){
        if(gain!=int(volume)){
            if(!SDL_SetAudioStreamGain(stream.get(),volume/100.f))throw std::runtime_error(SDL_GetError());
            gain=int(volume);
        }
        auto &source=decoder.source;
        const int bytesPerFrame=int(source.channels*sizeof(drmp3_int16));
        const int target=int(source.sampleRate)*bytesPerFrame/12;
        int queued=SDL_GetAudioStreamQueued(stream.get());
        if(queued<0)throw std::runtime_error(SDL_GetError());
        std::array<drmp3_int16,2048> buffer;
        const auto capacity=buffer.size()/source.channels;
        while(queued<target){
            auto frames=drmp3_read_pcm_frames_s16(&source,capacity,buffer.data());
            if(!frames){
                if(!drmp3_seek_to_pcm_frame(&source,0))throw std::runtime_error("Could not loop the menu music");
                frames=drmp3_read_pcm_frames_s16(&source,capacity,buffer.data());
                if(!frames)throw std::runtime_error("The menu music contains no audio frames");
            }
            const int bytes=int(frames)*bytesPerFrame;
            if(!SDL_PutAudioStreamData(stream.get(),buffer.data(),bytes))throw std::runtime_error(SDL_GetError());
            queued+=bytes;
        }
        if(!started){
            if(!SDL_ResumeAudioStreamDevice(stream.get()))throw std::runtime_error(SDL_GetError());
            started=true;
        }
    }
};

MenuMusic::MenuMusic(std::filesystem::path file):path(std::move(file)){}
MenuMusic::~MenuMusic()=default;

void MenuMusic::update(bool inCollectionMenu,unsigned volume){
    if(!inCollectionMenu){playback.reset();attempted=false;return;}
    try{
        if(!attempted){attempted=true;playback=std::make_unique<Playback>(path);}
        if(playback)playback->pump(volume);
    }catch(const std::exception &error){
        SDL_LogWarn(SDL_LOG_CATEGORY_AUDIO,"Menu music: %s",error.what());
        playback.reset();
    }
}
}
