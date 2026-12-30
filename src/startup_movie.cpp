#include "startup_movie.h"
#include <SDL3/SDL.h>
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <utility>
#include <filesystem>
#include <memory>
#include <stdexcept>
#include <string>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <mfapi.h>
#include <mfmediaengine.h>
#ifdef hyper
#undef hyper
#endif
#ifdef small
#undef small
#endif
#include <oleauto.h>

namespace alpha::startup_movie_detail {
template<class T> class Com {
    T* value_=nullptr;
public:
    Com()=default;
    Com(const Com&)=delete;
    Com& operator=(const Com&)=delete;
    ~Com(){reset();}
    T* get()const{return value_;}
    T* operator->()const{return value_;}
    T** put(){reset();return &value_;}
    void reset(){if(auto* p=std::exchange(value_,nullptr))p->Release();}
    void attach(T* value){reset();value_=value;}
};
inline void check(HRESULT result,const char* operation){
    if(FAILED(result))throw std::runtime_error(std::string("Intro video ")+operation+" failed ("+std::to_string(std::uint32_t(result))+")");
}
class Notify final:public IMFMediaEngineNotify {
    std::atomic<ULONG> references_{1};
public:
    std::atomic<bool> ready{false},ended{false};
    std::atomic<HRESULT> error{S_OK};
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid,void** result)override{
        if(!result)return E_POINTER;
        *result=nullptr;
        if(iid!=__uuidof(IUnknown)&&iid!=__uuidof(IMFMediaEngineNotify))return E_NOINTERFACE;
        *result=static_cast<IMFMediaEngineNotify*>(this);AddRef();return S_OK;
    }
    ULONG STDMETHODCALLTYPE AddRef()override{return ++references_;}
    ULONG STDMETHODCALLTYPE Release()override{const auto n=--references_;if(!n)delete this;return n;}
    HRESULT STDMETHODCALLTYPE EventNotify(DWORD event,DWORD_PTR first,DWORD second)override{
        if(event==MF_MEDIA_ENGINE_EVENT_CANPLAY)ready=true;
        if(event==MF_MEDIA_ENGINE_EVENT_ENDED)ended=true;
        if(event==MF_MEDIA_ENGINE_EVENT_ERROR)error=FAILED(HRESULT(second))?HRESULT(second):E_FAIL;
        if(event==MF_MEDIA_ENGINE_EVENT_NOTIFYSTABLESTATE&&first)SetEvent(reinterpret_cast<HANDLE>(first));
        return S_OK;
    }
};
inline std::wstring fileUrl(const std::filesystem::path& path){
    const auto source=std::filesystem::absolute(path).lexically_normal().generic_u8string();
    std::wstring result=source.starts_with(u8"//")?L"file:":L"file:///";
    constexpr wchar_t hex[]=L"0123456789ABCDEF";
    for(unsigned char c:source){
        if((c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||c=='/'||c==':'||c=='-'||c=='_'||c=='.'||c=='~')result+=wchar_t(c);
        else{result+=L'%';result+=hex[c>>4];result+=hex[c&15];}
    }
    return result;
}
}
#endif

#include "intro_reader.h"
#include <fstream>
namespace alpha {
// Fallback: native Windows Media Engine owns decoding, presentation and the A/V clock.
// Its child window is destroyed before the SDL logo/menu resumes, and the
// engine is shut down on every skip, error, end-of-stream and application exit.
class NativeStartupMovie {
#ifdef _WIN32
    using Notify=startup_movie_detail::Notify;
    template<class T>using Com=startup_movie_detail::Com<T>;
    HMODULE foundation_=nullptr;
    decltype(&MFStartup) startFoundation_=nullptr;
    decltype(&MFShutdown) stopFoundation_=nullptr;
    decltype(&MFCreateAttributes) createAttributes_=nullptr;
    HWND parent_=nullptr,window_=nullptr;
    Com<IMFMediaEngine> engine_;
    Com<IMFMediaEngineEx> extended_;
    Com<Notify> notify_;
    bool uninitializeCom_=false,foundationStarted_=false,playRequested_=false;
    int width_=-1,height_=-1;
    DWORD videoWidth_=16,videoHeight_=9;
    Uint64 openedAt_=0,lastProgressAt_=0;
    double lastMediaTime_=-1;

    static LRESULT CALLBACK windowProc(HWND window,UINT message,WPARAM wParam,LPARAM lParam){
        if(message==WM_NCCREATE){auto* create=reinterpret_cast<CREATESTRUCTW*>(lParam);SetWindowLongPtrW(window,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(create->lpCreateParams));}
        auto* self=reinterpret_cast<NativeStartupMovie*>(GetWindowLongPtrW(window,GWLP_USERDATA));
        if(message==WM_LBUTTONDOWN||message==WM_LBUTTONUP){PostMessageW(GetParent(window),message,wParam,lParam);return 0;}
        if(message==WM_SETFOCUS){SetFocus(GetParent(window));return 0;}
        if(message==WM_PAINT){PAINTSTRUCT paint;BeginPaint(window,&paint);if(self)self->paint();EndPaint(window,&paint);return 0;}
        if(message==WM_ERASEBKGND)return 1;
        return DefWindowProcW(window,message,wParam,lParam);
    }
    void paint()noexcept{
        if(!extended_.get()||width_<=0||height_<=0)return;
        const double scale=std::min(double(width_)/videoWidth_,double(height_)/videoHeight_);
        const LONG w=LONG(videoWidth_*scale+.5),h=LONG(videoHeight_*scale+.5);
        const RECT destination{(width_-w)/2,(height_-h)/2,(width_+w)/2,(height_+h)/2};
        const MFARGB black{};extended_->UpdateVideoStream(nullptr,&destination,&black);
    }
    void resize(){
        RECT client{};
        if(!GetClientRect(parent_,&client))throw std::runtime_error("Intro video window is unavailable");
        if(width_==client.right&&height_==client.bottom)return;
        width_=client.right;height_=client.bottom;
        if(width_<=0||height_<=0)return;
        if(!SetWindowPos(window_,HWND_TOP,0,0,width_,height_,SWP_NOACTIVATE))throw std::runtime_error("Intro video resize failed");
        paint();
    }
    void initialize(SDL_Renderer* renderer,const std::filesystem::path& path){
        using startup_movie_detail::check;
        openedAt_=lastProgressAt_=SDL_GetTicksNS();
        if(!std::filesystem::is_regular_file(path))throw std::runtime_error("Intro video is missing");
        auto* sdlWindow=SDL_GetRenderWindow(renderer);
        parent_=static_cast<HWND>(SDL_GetPointerProperty(SDL_GetWindowProperties(sdlWindow),SDL_PROP_WINDOW_WIN32_HWND_POINTER,nullptr));
        if(!parent_)throw std::runtime_error("Intro video needs the collection window");
        const HRESULT com=CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
        if(SUCCEEDED(com))uninitializeCom_=true;else if(com!=RPC_E_CHANGED_MODE)check(com,"COM initialization");
        foundation_=LoadLibraryExW(L"mfplat.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);
        if(!foundation_)throw std::runtime_error("Windows video playback is unavailable");
        startFoundation_=reinterpret_cast<decltype(startFoundation_)>(GetProcAddress(foundation_,"MFStartup"));
        stopFoundation_=reinterpret_cast<decltype(stopFoundation_)>(GetProcAddress(foundation_,"MFShutdown"));
        createAttributes_=reinterpret_cast<decltype(createAttributes_)>(GetProcAddress(foundation_,"MFCreateAttributes"));
        if(!startFoundation_||!stopFoundation_||!createAttributes_)throw std::runtime_error("Windows video playback is incomplete");
        check(startFoundation_(MF_VERSION,MFSTARTUP_FULL),"initialization");foundationStarted_=true;
        static const ATOM registered=[](){WNDCLASSW type{};type.lpfnWndProc=windowProc;type.hInstance=GetModuleHandleW(nullptr);type.hCursor=LoadCursorW(nullptr,MAKEINTRESOURCEW(32512));type.hbrBackground=static_cast<HBRUSH>(GetStockObject(BLACK_BRUSH));type.lpszClassName=L"AlphaAnthologyStartupMovie";return RegisterClassW(&type);}();
        if(!registered)throw std::runtime_error("Intro video window registration failed");
        window_=CreateWindowExW(0,L"AlphaAnthologyStartupMovie",L"",WS_CHILD|WS_VISIBLE|WS_CLIPSIBLINGS|WS_CLIPCHILDREN,0,0,1,1,parent_,nullptr,GetModuleHandleW(nullptr),this);
        if(!window_)throw std::runtime_error("Intro video window creation failed");
        notify_.attach(new Notify);
        Com<IMFAttributes> attributes;check(createAttributes_(attributes.put(),2),"attributes");
        check(attributes->SetUnknown(MF_MEDIA_ENGINE_CALLBACK,notify_.get()),"notification setup");
        check(attributes->SetUINT64(MF_MEDIA_ENGINE_PLAYBACK_HWND,reinterpret_cast<UINT_PTR>(window_)),"video destination");
        Com<IMFMediaEngineClassFactory> factory;
        check(CoCreateInstance(CLSID_MFMediaEngineClassFactory,nullptr,CLSCTX_INPROC_SERVER,__uuidof(IMFMediaEngineClassFactory),reinterpret_cast<void**>(factory.put())),"player creation");
        check(factory->CreateInstance(0,attributes.get(),engine_.put()),"player initialization");
        check(engine_->QueryInterface(__uuidof(IMFMediaEngineEx),reinterpret_cast<void**>(extended_.put())),"video rendering interface");
        check(engine_->SetAutoPlay(FALSE),"autoplay configuration");
        check(engine_->SetLoop(FALSE),"loop configuration");
        check(engine_->SetPreload(MF_MEDIA_ENGINE_PRELOAD_AUTOMATIC),"preload configuration");
        const auto url=startup_movie_detail::fileUrl(path);
        BSTR source=SysAllocStringLen(url.data(),UINT(url.size()));
        if(!source)throw std::bad_alloc();
        const HRESULT selected=engine_->SetSource(source);SysFreeString(source);check(selected,"source selection");
        resize();check(engine_->Load(),"load");
    }
    void close()noexcept{
        if(engine_.get())engine_->Shutdown();
        extended_.reset();engine_.reset();notify_.reset();
        if(window_){DestroyWindow(window_);window_=nullptr;}
        if(foundationStarted_){stopFoundation_();foundationStarted_=false;}
        if(foundation_){FreeLibrary(foundation_);foundation_=nullptr;}
        if(uninitializeCom_){CoUninitialize();uninitializeCom_=false;}
    }
#endif
public:
    NativeStartupMovie()=default;
    NativeStartupMovie(const NativeStartupMovie&)=delete;
    NativeStartupMovie& operator=(const NativeStartupMovie&)=delete;
    ~NativeStartupMovie(){
#ifdef _WIN32
        close();
#endif
    }
    static std::unique_ptr<NativeStartupMovie> open(SDL_Renderer* renderer,const std::filesystem::path& path){
        auto movie=std::make_unique<NativeStartupMovie>();
#ifdef _WIN32
        movie->initialize(renderer,path);
#else
        (void)renderer;(void)path;throw std::runtime_error("Native startup movie playback requires Windows");
#endif
        return movie;
    }
    bool tick(){
#ifdef _WIN32
        startup_movie_detail::check(notify_->error.load(),"decode");
        if(notify_->ended.load())return true;
        if(notify_->ready.load()&&!playRequested_){
            DWORD w=0,h=0;
            if(SUCCEEDED(engine_->GetNativeVideoSize(&w,&h))&&w&&h){videoWidth_=w;videoHeight_=h;}
            paint();startup_movie_detail::check(engine_->Play(),"play");playRequested_=true;
        }
        const auto now=SDL_GetTicksNS();
        if(!playRequested_&&now-openedAt_>15000000000ull)throw std::runtime_error("Intro video did not become ready");
        if(playRequested_){
            const double position=engine_->GetCurrentTime();
            if(std::isfinite(position)&&position>lastMediaTime_+.0001){lastMediaTime_=position;lastProgressAt_=now;}
            if(now-lastProgressAt_>15000000000ull)throw std::runtime_error("Intro video playback stopped advancing");
        }
        resize();return engine_->IsEnded()!=FALSE;
#else
        return true;
#endif
    }
};
}

namespace alpha {
struct StartupMovie::Impl {
    std::unique_ptr<NativeStartupMovie> movie;
#ifdef _WIN32
    std::unique_ptr<intro::Reader> reader;
    SDL_Renderer* renderer=nullptr;
    std::filesystem::path path;
    void fallback(const std::exception& error){
        reader.reset();
        try{
            auto dir=path.parent_path().parent_path().parent_path()/"logs";
            std::error_code ec;std::filesystem::create_directories(dir,ec);
            std::ofstream(dir/"Startup_Intro.log",std::ios::app)<<"SDL intro playback: "<<error.what()<<". Trying Windows Media Engine.\n";
        }catch(...){}
        movie=NativeStartupMovie::open(renderer,path);
    }
#endif
};
StartupMovie::StartupMovie():impl_(std::make_unique<Impl>()){}
StartupMovie::~StartupMovie()=default;
std::unique_ptr<StartupMovie> StartupMovie::open(SDL_Renderer* renderer,const std::filesystem::path& path){
    auto movie=std::unique_ptr<StartupMovie>(new StartupMovie);
    auto& impl=*movie->impl_;
#ifdef _WIN32
    impl.renderer=renderer;impl.path=path;
    try{
        impl.reader=std::make_unique<intro::Reader>();
        impl.reader->open(renderer,path);
    }catch(const std::exception& e){impl.fallback(e);}
#else
    impl.movie=NativeStartupMovie::open(renderer,path);
#endif
    return movie;
}
bool StartupMovie::tick(){
#ifdef _WIN32
    if(impl_->reader){
        try{return impl_->reader->tick();}
        catch(const std::exception& e){impl_->fallback(e);}
    }
#endif
    return impl_->movie->tick();
}
}
