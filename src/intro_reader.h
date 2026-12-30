#pragma once
#include <SDL3/SDL.h>
#include <algorithm>
#include <memory>
#include <stdexcept>
#include <filesystem>
#include <string>
#ifdef _WIN32
#include <mfreadwrite.h>
#include <mferror.h>
#endif
namespace alpha::intro {
inline void ok(bool value){if(!value)throw std::runtime_error(SDL_GetError());}
class Frames {
    SDL_Renderer* renderer_=nullptr;
    SDL_Texture* texture_=nullptr;
    int w_=0,h_=0;
public:
    Frames()=default;
    Frames(const Frames&)=delete;
    ~Frames(){SDL_DestroyTexture(texture_);}
    void open(SDL_Renderer* renderer,int w,int h){
        if(!renderer||w<=0||h<=0||w>4096||h>2304||(w&1)||(h&1))throw std::runtime_error("Invalid movie frame dimensions");
        renderer_=renderer;w_=w;h_=h;
        auto props=SDL_CreateProperties();ok(props!=0);
        SDL_SetNumberProperty(props,SDL_PROP_TEXTURE_CREATE_COLORSPACE_NUMBER,SDL_COLORSPACE_BT709_LIMITED);
        SDL_SetNumberProperty(props,SDL_PROP_TEXTURE_CREATE_FORMAT_NUMBER,SDL_PIXELFORMAT_NV12);
        SDL_SetNumberProperty(props,SDL_PROP_TEXTURE_CREATE_ACCESS_NUMBER,SDL_TEXTUREACCESS_STREAMING);
        SDL_SetNumberProperty(props,SDL_PROP_TEXTURE_CREATE_WIDTH_NUMBER,w);
        SDL_SetNumberProperty(props,SDL_PROP_TEXTURE_CREATE_HEIGHT_NUMBER,h);
        texture_=SDL_CreateTextureWithProperties(renderer,props);
        SDL_DestroyProperties(props);ok(texture_!=nullptr);
        ok(SDL_SetTextureScaleMode(texture_,SDL_SCALEMODE_LINEAR));
    }
    void present(const Uint8* data,size_t length){
        const size_t plane=size_t(w_)*h_;
        if(!data||length<plane+plane/2)throw std::runtime_error("Incomplete NV12 movie frame");
        ok(SDL_UpdateNVTexture(texture_,nullptr,data,w_,data+plane,w_));
        int w,h;ok(SDL_GetRenderOutputSize(renderer_,&w,&h));
        if(w<=0||h<=0)return;
        const float s=std::min(float(w)/w_,float(h)/h_);
        SDL_FRect view{(w-s*w_)*.5f,(h-s*h_)*.5f,s*w_,s*h_};
        ok(SDL_SetRenderDrawColor(renderer_,0,0,0,255));ok(SDL_RenderClear(renderer_));
        ok(SDL_RenderTexture(renderer_,texture_,nullptr,&view));ok(SDL_RenderPresent(renderer_));
    }
};
#ifdef _WIN32
// Decode into the collection renderer. A Direct3D swap chain can cover a
// separate child window during fullscreen and selection transitions.
using startup_movie_detail::Com;
using startup_movie_detail::check;
class Reader {
    HMODULE plat_=nullptr,read_=nullptr;
    decltype(&MFShutdown) stop_=nullptr;
    decltype(&MFCreateMediaType) newType_=nullptr;
    decltype(&MFCreateSourceReaderFromURL) openReader_=nullptr;
    Com<IMFSourceReader> source_;
    SDL_AudioStream* audio_=nullptr;
    Frames frames_;
    bool co_=false,mf_=false,videoSeen_=false,ending_=false;
    Uint64 began_=0,lastSample_=0;
    LONGLONG videoTime_=0;
    static constexpr DWORD video=MF_SOURCE_READER_FIRST_VIDEO_STREAM,audio=MF_SOURCE_READER_FIRST_AUDIO_STREAM;
    template<class F> static F proc(HMODULE h,const char* name){
        if(h)if(auto p=GetProcAddress(h,name))return reinterpret_cast<F>(p);
        throw std::runtime_error(std::string("Unavailable movie decoder entry ")+name);
    }
    void configure(DWORD index,REFGUID kind,REFGUID subtype,Com<IMFMediaType>& format){
        Com<IMFMediaType> desired;
        check(newType_(desired.put()),"format creation");
        check(desired->SetGUID(MF_MT_MAJOR_TYPE,kind),"track type");
        check(desired->SetGUID(MF_MT_SUBTYPE,subtype),"pixel or sample format");
        check(source_->SetStreamSelection(index,TRUE),"track enable");
        check(source_->SetCurrentMediaType(index,nullptr,desired.get()),"decoder output");
        check(source_->GetCurrentMediaType(index,format.put()),"decoder parameters");
    }
public:
    Reader()=default;
    Reader(const Reader&)=delete;
    ~Reader(){
        if(audio_)SDL_DestroyAudioStream(audio_);
        source_.reset();
        if(mf_)stop_();
        if(read_)FreeLibrary(read_);
        if(plat_)FreeLibrary(plat_);
        if(co_)CoUninitialize();
    }
    void open(SDL_Renderer* renderer,const std::filesystem::path& file){
        HRESULT hr=CoInitializeEx(nullptr,COINIT_MULTITHREADED);
        if(SUCCEEDED(hr))co_=true;else if(hr!=RPC_E_CHANGED_MODE)check(hr,"COM");
        plat_=LoadLibraryExW(L"mfplat.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);
        read_=LoadLibraryExW(L"mfreadwrite.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);
        auto start=proc<decltype(&MFStartup)>(plat_,"MFStartup");
        stop_=proc<decltype(stop_)>(plat_,"MFShutdown");
        newType_=proc<decltype(newType_)>(plat_,"MFCreateMediaType");
        openReader_=proc<decltype(openReader_)>(read_,"MFCreateSourceReaderFromURL");
        check(start(MF_VERSION,MFSTARTUP_FULL),"startup");mf_=true;
        check(openReader_(file.c_str(),nullptr,source_.put()),"file open");
        check(source_->SetStreamSelection(MF_SOURCE_READER_ALL_STREAMS,FALSE),"track selection");
        Com<IMFMediaType> vf,af;
        configure(video,MFMediaType_Video,MFVideoFormat_NV12,vf);
        UINT64 dims=0;check(vf->GetUINT64(MF_MT_FRAME_SIZE,&dims),"picture size");
        frames_.open(renderer,int(dims>>32),int(dims&0xffffffffu));
        configure(audio,MFMediaType_Audio,MFAudioFormat_PCM,af);
        UINT32 hz=0,n=0,bits=0;
        check(af->GetUINT32(MF_MT_AUDIO_SAMPLES_PER_SECOND,&hz),"audio rate");
        check(af->GetUINT32(MF_MT_AUDIO_NUM_CHANNELS,&n),"audio channels");
        check(af->GetUINT32(MF_MT_AUDIO_BITS_PER_SAMPLE,&bits),"audio samples");
        if(bits!=16||n!=2||hz!=44100)throw std::runtime_error("Unexpected movie audio format");
        SDL_AudioSpec pcm{SDL_AUDIO_S16LE,int(n),int(hz)};
        audio_=SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK,&pcm,nullptr,nullptr);
        lastSample_=SDL_GetTicksNS();
    }
    bool tick(){
        Uint64 now=SDL_GetTicksNS();
        if(!began_)began_=now;
        LONGLONG elapsed=LONGLONG((now-began_)/100);
        if(ending_){
            if(!videoSeen_)throw std::runtime_error("Movie ended without a picture");
            return elapsed>=videoTime_+333333 && (!audio_||SDL_GetAudioStreamQueued(audio_)<=0||elapsed>videoTime_+3000000);
        }
        if(videoSeen_&&elapsed<videoTime_+333333)return false;
        if(now-lastSample_>5000000000ULL)throw std::runtime_error("Movie decoder stalled");
        // Bound work per pump so a mode switch or skip stays responsive.
        for(int i=0;i<12;i++){
            bool wantAudio=audio_&&!audioDone_&&SDL_GetAudioStreamQueued(audio_)<44100;
            DWORD flags=0;LONGLONG stamp=0;Com<IMFSample> sample;
            check(source_->ReadSample(wantAudio?audio:video,0,nullptr,&flags,&stamp,sample.put()),"sample");
            if(flags&MF_SOURCE_READERF_ERROR)throw std::runtime_error("Movie sample failure");
            if(flags&MF_SOURCE_READERF_ENDOFSTREAM){
                if(wantAudio){SDL_FlushAudioStream(audio_);audioDone_=true;}
                else{ending_=true;break;}
            }
            if(!sample.get())continue;
            lastSample_=SDL_GetTicksNS();
            Com<IMFMediaBuffer> buffer;check(sample->ConvertToContiguousBuffer(buffer.put()),"frame buffer");
            BYTE* p=nullptr;DWORD bytes=0;check(buffer->Lock(&p,nullptr,&bytes),"sample access");
            struct Unlock{IMFMediaBuffer* data;~Unlock(){data->Unlock();}} unlock{buffer.get()};
            if(wantAudio){ok(SDL_PutAudioStreamData(audio_,p,int(bytes)));continue;}
            frames_.present(p,bytes);
            if(!videoSeen_){
                videoSeen_=true;began_=SDL_GetTicksNS();
                if(audio_)SDL_ResumeAudioStreamDevice(audio_);
            }
            videoTime_=std::max<LONGLONG>(0,stamp);
            break;
        }
        return false;
    }
private:
    bool audioDone_=false;
};
#endif
}
