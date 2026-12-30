#include "window_shortcut.h"
#include "display_prefs.h"
// Native MAX desktop host. All original CPU entry points are AOT C functions.
#define SDL_MAIN_HANDLED
#include "exit_game_prompt.h"
#include "max_runtime.h"
#include "build_version.h"
#include "menu_brand.h"
#include "bezel_art.h"
#include "max/d3d11_renderer.h"
#include "max/graphics_bridge.h"
#include "max/window_queue.h"
#include "max/frame_pacing.h"
#include "anthology_timing.h"
#include <psprecomp/host_policy.h>
#include <atomic>
#include <thread>
#include <condition_variable>
#include "max_psp_firmware.h"
#include "max_video_output.h"
#include "max_audio_output.h"
#include "max/host_wait.h"
#include "max/host_shutdown.h"
#include "max_clock.h"
#include "max_controls.h"
#include "crash_report.h"
#include "control_catalog.h"
#include "presentation_options.h"
#include "video_viewport.h"
#include "../third_party/RecompHostKit/include/recomp_hostkit/clock.hpp"
#include "../third_party/RecompHostKit/include/recomp_hostkit/overlay_sdl.hpp"
#include "../third_party/RecompHostKit/include/recomp_hostkit/presentation.hpp"
#include <psprecomp/hle.h>
#include <psprecomp/dispatch.h>
#include <psprecomp/recomp_rt.h>
#include <SDL3/SDL_main.h>
#include <sodium.h>
#include <array>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include <vector>
#ifdef ALPHA_MAX_NATIVE_LAYOUT
extern "C" int alpha_max_native_layout_wide(void);
#endif

namespace {
namespace fs=std::filesystem;
using namespace rhk::ui;
struct InputEvent {uint64_t frame;uint32_t buttons;};
std::vector<InputEvent> script;
uint64_t nativeEntries,hleCalls;
std::string utf8(const fs::path &path){auto s=path.u8string();return {reinterpret_cast<const char *>(s.data()),s.size()};}
[[noreturn]] void fatal(const char *reason,uint32_t address){
    alpha::crash::guestPC=address;alpha::crash::report(reason);
    std::fprintf(stderr,"MAX_NATIVE_ERROR %s at %08X; entries=%llu missing=%llu bad_memory=%llu\n",reason,address,
        (unsigned long long)nativeEntries,(unsigned long long)psp_dispatch_misses(),(unsigned long long)psp_mem_bad_access);
    psp_hle_dump_recent(stderr);std::fflush(nullptr);std::_Exit(70);
}
void missing(uint32_t address){fatal("untranslated CPU target",address);}
void memoryFault(uint32_t address,int,int){fatal("invalid guest memory",address);}
Theme maxTheme(){Theme t;t.brand_title=ALPHA_COLLECTION_TITLE;t.brand_subtitle="STREET FIGHTER ALPHA 3 MAX";return t;}
class Desktop {
    SDL_Window *window_;SDL_Renderer *renderer_;
    alpha::max::D3D11Renderer gpu_;
    alpha::max::WindowQueue graphics_;
    std::thread worker_;
    std::atomic<bool> stop_{false},workerDone_{false},originalWide_{false},frameWide_{false};
    std::atomic<bool> bootFrame_{true};
    std::atomic<int> wideRequest_{-1};
    std::atomic<uint32_t> controls_{0};
    std::atomic<uint64_t> published_{0},frameNumber_{0};
    std::mutex frameMutex_;std::condition_variable frameWake_;uint64_t released_=0;
    alpha::MenuBrand brand_;
    SdlOverlay overlay_;
    rhk::ui::InputMapper input_{alpha::controlActions()};
    Menu menu_;
    std::unique_ptr<alpha::MaxAudioOutput> audio_;
    alpha::MaxClock clock_;
    fs::path preferences_;
    alpha::PresentationOptions settings_;
    alpha::BezelArt bezel_;
    alpha::max::FramePacing pacing_;
    bool running_=true,blockButtons_=false;
    bool audioPaused_=false,vsyncSupported_=false;
    uint32_t buttons_=0;uint8_t analogX_=128,analogY_=128;
    uint64_t consumed_=0;
    uint64_t fpsStart_=0,fpsFrames_=0;double measuredFps_=0;bool showFps_=true;
    std::atomic<uint64_t> workerResumeNs_{0},buildNs_{0},buildCount_{0},guestTimeUs_{0};
    uint64_t submitNs_=0,readbackNs_=0,presentNs_=0,packetCount_=0,primitiveCount_=0,readbackCount_=0;
    unsigned remapAction_=0;
    bool redraw_=true;
    uint64_t gamePresents_=0,uiPresents_=0;
    void logPacing(){
        double refresh=0;const auto* mode=SDL_GetCurrentDisplayMode(SDL_GetDisplayForWindow(window_));
        if(mode)refresh=mode->refresh_rate_denominator>0&&mode->refresh_rate_numerator>0?double(mode->refresh_rate_numerator)/mode->refresh_rate_denominator:mode->refresh_rate;
        std::fprintf(stderr,"MAX_PACING clock=monotonic-native target_hz=59.637405 display_hz=%.6f vsync_requested=%d vsync_applied=%d worker_release=before_present idle_gameplay_present=false catch_up_burst=false\n",refresh,int(settings_.vsync),int(vsyncSupported_));
    }
    Row action(std::string id,std::string name,std::function<void()> fn){
        Row r;r.id=std::move(id);r.label=std::move(name);
        r.activate=[this,fn]{try{fn();}catch(const std::exception &e){menu_.notice(e.what());}};return r;
    }
    Row choice(std::string id,std::string name,std::function<std::string()> value,std::function<void(int)> fn){
        auto r=action(std::move(id),std::move(name),[fn]{fn(1);});r.kind=Kind::Choice;r.value=std::move(value);
        r.adjust=[this,fn](int d){try{fn(d);}catch(const std::exception &e){menu_.notice(e.what());}};return r;
    }
    void save(){settings_.original=settings_.integerPixels;std::string error;if(!atomic_write(preferences_/"max-settings.ini",settings_.encode(),error))throw std::runtime_error(error);}
    void audioSettings(){if(audio_){audio_->gain(settings_.muted?0:settings_.volume);audio_->mono(settings_.mono);}}
    alpha::shell::FullscreenShortcut fullscreenShortcut_;
    void fullscreen(){if(!SDL_SetWindowFullscreen(window_,!settings_.fullscreen))throw std::runtime_error(SDL_GetError());settings_.fullscreen=!settings_.fullscreen;redraw_=true;logPacing();save();}
    void size(int d){constexpr std::array<std::pair<unsigned,unsigned>,4> sizes{{{1280,720},{1920,1080},{2560,1440},{3840,2160}}};
        unsigned i=1;for(unsigned n=0;n<sizes.size();++n)if(sizes[n]==std::pair{settings_.windowWidth,settings_.windowHeight})i=n;
        auto next=sizes[(i+(d<0?3:1))%sizes.size()];if(!SDL_SetWindowSize(window_,next.first,next.second))throw std::runtime_error(SDL_GetError());
        settings_.windowWidth=next.first;settings_.windowHeight=next.second;save();}
    alpha::DisplayPrefs display_;
    Page page(std::string_view id){
        if(id=="filters")return display_.page(menu_,[this]{if(wide())wideRequest_=false;settings_.integerPixels=false;save();},wide());

        if(id==alpha::exitGamePageId)return alpha::exitGamePage(menu_,[this]{running_=false;});
        Page p;
        if(id=="root"||id=="pause"){
            p.title=ALPHA_COLLECTION_TITLE;p.description="STREET FIGHTER ALPHA 3 MAX";p.root=true;
            p.rows={action("resume","RESUME",[this]{menu_.close();}),action("video","VIDEO OPTIONS",[this]{menu_.navigate("video");}),
                action("audio","AUDIO OPTIONS",[this]{menu_.navigate("audio");}),action("controls","CONTROLS",[this]{menu_.navigate("controls");}),
                action("exit","RETURN TO GAME SELECT",[this]{alpha::requestGameExit(menu_);})};
        }else if(id=="video"){
            p.title="VIDEO OPTIONS";p.description="DIRECT3D / 59.637405 HZ / 1080P PRESENTATION";
            p.rows.push_back(choice("screen","GAME SCREEN SIZE",[this]{return wide()?"16:9":"4:3";},[this](int){display_.clearFill();wideRequest_=!wide();}));
            p.rows.push_back(choice("integer","INTEGER PIXELS",[this]{return settings_.integerPixels?"ON":"OFF";},[this](int){display_.clearFill();settings_.integerPixels=!settings_.integerPixels;save();}));
            p.rows.push_back(alpha::DisplayPrefs::link(menu_));
            p.rows.push_back(choice("fullscreen","FULLSCREEN",[this]{return settings_.fullscreen?"ON":"OFF";},[this](int){fullscreen();}));
            auto window=choice("size","WINDOW SIZE",[this]{return std::to_string(settings_.windowWidth)+" x "+std::to_string(settings_.windowHeight);},[this](int d){size(d);});window.enabled=[this]{return !settings_.fullscreen;};p.rows.push_back(window);
            auto sync=choice("vsync","VSYNC",[this]{return vsyncSupported_?(settings_.vsync?"ON":"OFF"):"UNAVAILABLE";},[this](int){if(vsyncSupported_){if(!SDL_SetRenderVSync(renderer_,!settings_.vsync))throw std::runtime_error(SDL_GetError());settings_.vsync=!settings_.vsync;logPacing();save();}});sync.enabled=[this]{return vsyncSupported_;};p.rows.push_back(sync);
            p.rows.push_back(action("defaults","RESTORE VIDEO DEFAULTS",[this]{if(settings_.fullscreen)fullscreen();settings_.integerPixels=false;display_.set(false,alpha::DisplayPrefs::normal);settings_.filter=alpha::VideoFilter::Normal2x;settings_.windowWidth=1920;settings_.windowHeight=1080;if(!SDL_SetWindowSize(window_,1920,1080))throw std::runtime_error(SDL_GetError());if(vsyncSupported_){if(!SDL_SetRenderVSync(renderer_,true))throw std::runtime_error(SDL_GetError());settings_.vsync=true;}logPacing();save();}));
            p.rows.push_back(choice("fps","FPS COUNTER / F10",[this]{return showFps_?"ON":"OFF";},[this](int){showFps_=!showFps_;}));
            p.rows.push_back(choice("bezel","BEZEL ART",[this]{return settings_.bezel?"ON":"OFF";},[this](int){settings_.bezel=!settings_.bezel;save();}));
            alpha::DisplayPrefs::guard(p.rows.back(),display_.allowArt(wide()));
        }else if(id=="audio"){
            p.title="AUDIO OPTIONS";p.description=audio_?"NATIVE GAME AUDIO":"NO AUDIO OUTPUT DEVICE AVAILABLE";
            p.rows.push_back(choice("volume","MASTER VOLUME",[this]{return std::to_string(settings_.volume)+"%";},[this](int d){settings_.volume=std::clamp(int(settings_.volume)+(d<0?-5:5),0,100);audioSettings();save();}));
            p.rows.push_back(choice("mute","MUTE AUDIO",[this]{return settings_.muted?"ON":"OFF";},[this](int){settings_.muted=!settings_.muted;audioSettings();save();}));
            p.rows.push_back(choice("mono","SOUND MODE",[this]{return settings_.mono?"MONAURAL":"STEREO";},[this](int){settings_.mono=!settings_.mono;audioSettings();save();}));
        }else if(id=="controls"){
            p.title="CONTROLS";p.description="HOST CONTROLS / ORIGINAL BUTTON CONFIG REMAINS AVAILABLE IN GAME";
            p.rows.push_back(choice("device","CONTROLLER",[this]{return input_.device_name(0);},[this](int d){auto devices=input_.devices();if(devices.empty())return;auto current=input_.device(0);unsigned i=0;for(unsigned n=0;n<devices.size();++n)if(current&&devices[n].id==SDL_GetGamepadID(current))i=n;input_.select_device(0,devices[(i+devices.size()+(d<0?-1:1))%devices.size()].id);}));
            p.rows.push_back(action("keyboard","KEYBOARD MAPPING",[this]{menu_.navigate("keyboard");}));
            p.rows.push_back(action("gamepad","CONTROLLER MAPPING",[this]{menu_.navigate("gamepad");}));
            p.rows.push_back(action("defaults","RESTORE CONTROL DEFAULTS",[this]{input_.reset();std::string error;if(!input_.save(preferences_/"controllers.ini",error))throw std::runtime_error(error);}));
        }else if(id=="keyboard"||id=="gamepad"){
            const bool keyboard=id=="keyboard";p.title=keyboard?"KEYBOARD MAPPING":"CONTROLLER MAPPING";
            for(unsigned i=0;i<input_.count();++i){auto r=action(std::to_string(i),input_.action(i).name,[this,i,keyboard]{remapAction_=i;input_.capture(keyboard?Capture::Keyboard:Capture::Gamepad,0,i);});r.kind=Kind::Choice;r.value=[this,i,keyboard]{return keyboard?std::string(SDL_GetScancodeName(input_.key(0,i))):input_.label(input_.binding(0,i));};p.rows.push_back(r);}
        }
        return p;
    }
    rhk::FilterFlags filters()const{

        return display_.flags;
    }
    bool wide()const{int request=wideRequest_.load();return request<0?originalWide_.load():bool(request);}
    void drainGraphics(){graphics_.drain([this](const auto& p){auto start=SDL_GetTicksNS();gpu_.submit(p);submitNs_+=SDL_GetTicksNS()-start;++packetCount_;primitiveCount_+=p.commands.size();},[this](auto target){auto start=SDL_GetTicksNS();auto result=gpu_.readEncoded(target);readbackNs_+=SDL_GetTicksNS()-start;++readbackCount_;return result;});}
    void releaseFrame(uint64_t sequence){{std::lock_guard lock(frameMutex_);released_=std::max(released_,sequence);workerResumeNs_=clock_.microseconds()*1000;}frameWake_.notify_all();}
    void draw(){
        int w=0,h=0;if(!SDL_GetRenderOutputSize(renderer_,&w,&h))throw std::runtime_error(SDL_GetError());
        const bool nativeWide=frameWide_.load();const unsigned sourceWidth=nativeWide?512:ALPHA_MAX_WIDTH;
        auto mode=settings_.integerPixels?alpha::DisplayMode::IntegerPixels:nativeWide?alpha::DisplayMode::Wide:alpha::DisplayMode::Authentic;
        auto v=alpha::VideoViewport(w,h,sourceWidth,ALPHA_MAX_HEIGHT,mode);
        v=display_.view(v,w,h,nativeWide);
        SDL_SetRenderDrawColor(renderer_,0,0,0,255);SDL_RenderClear(renderer_);
        gpu_.draw(0x04088000u,nativeWide?0:48,0,sourceWidth,ALPHA_MAX_HEIGHT,{float(v.x),float(v.y),float(v.width),float(v.height)},filters());
        if(settings_.bezel&&!menu_.active()&&display_.allowArt(wide())&&!nativeWide)bezel_.draw(renderer_,w,h,v);
        if(menu_.active())overlay_.draw(menu_);
        if(showFps_&&!menu_.active())overlay_.canvas([this](auto& painter){char label[48];if(measuredFps_>0)std::snprintf(label,sizeof(label),"%.2f FPS",measuredFps_);else std::snprintf(label,sizeof(label),"-- FPS");painter.rect(1740,16,160,40,0x10141cce);painter.text(label,1754,20,0xffffffff,true);});
    }
    void events(double dt){
        bool before=menu_.is_open();SDL_Event event;
        while(SDL_PollEvent(&event)){
            if(fullscreenShortcut_.handle(event,[&]{fullscreen();}))continue;
            if(event.type==SDL_EVENT_QUIT){alpha::requestGameExit(menu_);continue;}
            if(event.type==SDL_EVENT_WINDOW_EXPOSED||event.type==SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED)redraw_=true;
            if(event.type==SDL_EVENT_WINDOW_DISPLAY_CHANGED||event.type==SDL_EVENT_WINDOW_DISPLAY_SCALE_CHANGED){redraw_=true;logPacing();}
            if(event.type==SDL_EVENT_WINDOW_FOCUS_LOST){if(!menu_.is_open())menu_.open(false,"pause");continue;}
            if(event.type==SDL_EVENT_WINDOW_RESIZED&&!settings_.fullscreen){int w,h;SDL_GetWindowSize(window_,&w,&h);if(w>=640&&h>=360&&w<=8192&&h<=8192){settings_.windowWidth=w;settings_.windowHeight=h;save();}}
            auto mapped=input_.event(event);
            if(mapped==rhk::ui::InputEvent::Changed){std::string error;menu_.notice(input_.save(preferences_/"controllers.ini",error)?"BINDING SAVED":error);continue;}
            if(mapped==rhk::ui::InputEvent::Capturing||mapped==rhk::ui::InputEvent::Cancelled)continue;
            if(event.type==SDL_EVENT_KEY_DOWN&&!event.key.repeat&&event.key.scancode==SDL_SCANCODE_F11){fullscreen();continue;}
            if(event.type==SDL_EVENT_KEY_DOWN&&!event.key.repeat&&event.key.scancode==SDL_SCANCODE_F10){showFps_=!showFps_;continue;}
            if(!menu_.is_open()&&event.type==SDL_EVENT_KEY_DOWN&&event.key.scancode==SDL_SCANCODE_ESCAPE){menu_.open(false,"pause");continue;}
            overlay_.event(event,menu_);
        }
        overlay_.update(dt,menu_);
        if(before&&!menu_.is_open())blockButtons_=true;
        auto bits=input_.sample(0);if(blockButtons_){if(bits==0)blockButtons_=false;bits=0;}
        buttons_=menu_.is_open()?0:alpha::MaxButtons(bits);analogX_=analogY_=128;
        if(auto *pad=input_.device(0);pad&&!menu_.is_open()&&!blockButtons_){analogX_=alpha::MaxAnalog(SDL_GetGamepadAxis(pad,SDL_GAMEPAD_AXIS_LEFTX));analogY_=alpha::MaxAnalog(SDL_GetGamepadAxis(pad,SDL_GAMEPAD_AXIS_LEFTY));}
        if(audio_&&audioPaused_!=menu_.is_open()){audio_->pause(menu_.is_open());audioPaused_=menu_.is_open();}
        clock_.pause(menu_.is_open());
        controls_=buttons_|(uint32_t(analogX_)<<16)|(uint32_t(analogY_)<<24);
        if(audio_&&!audio_->error().empty())throw std::runtime_error(audio_->error());
    }
public:
    Desktop(SDL_Window *window,SDL_Renderer *renderer):window_(window),renderer_(renderer),gpu_(renderer),brand_(renderer),overlay_(renderer),menu_([this](auto id){return page(id);},maxTheme()){
        graphics_.setWake([this]{std::lock_guard lock(frameMutex_);frameWake_.notify_all();});
        overlay_.set_brand(brand_.texture());
        char *path=SDL_GetPrefPath("NativeRecomp","AlphaAnthology");if(!path)throw std::runtime_error(SDL_GetError());preferences_=fs::u8path(path);SDL_free(path);
        std::string error;input_.load(preferences_/"controllers.ini",error);
        std::ifstream f(preferences_/"max-settings.ini",std::ios::binary|std::ios::ate);
        display_.load(preferences_,"max",settings_.filter);
        if(f){if(f.tellg()<0||f.tellg()>4096)throw std::runtime_error("Invalid MAX preferences");std::string text(size_t(f.tellg()),'\0');f.seekg(0);f.read(text.data(),text.size());settings_=alpha::PresentationOptions::decode(text);}
        if(display_.fill)wideRequest_=false;
        settings_.original=settings_.integerPixels; // Normal/Wide belongs to the original game; this host field tracks integer presentation only.
        if(!SDL_SetWindowSize(window_,settings_.windowWidth,settings_.windowHeight))throw std::runtime_error(SDL_GetError());
        if(settings_.fullscreen&&!SDL_SetWindowFullscreen(window_,true))throw std::runtime_error(SDL_GetError());
        vsyncSupported_=SDL_SetRenderVSync(renderer_,settings_.vsync);
        logPacing();
    }
    ~Desktop(){
        alpha::max::requestHostShutdown(clock_,stop_,frameWake_);
        try{while(worker_.joinable()&&!workerDone_){drainGraphics();SDL_Delay(1);}if(worker_.joinable())worker_.join();}
        catch(const std::exception& e){fatal(e.what(),0);}
    }
    void prepare(const fs::path &data){
        std::ifstream f(data/"image.bin",std::ios::binary|std::ios::ate);
        if(!f||f.tellg()!=2969492)throw std::runtime_error("MAX game data is missing or invalid");
        std::vector<uint8_t> image(size_t(f.tellg()));f.seekg(0);f.read(reinterpret_cast<char *>(image.data()),image.size());if(!f)throw std::runtime_error("Cannot read MAX game data");
        std::array<uint8_t,32> hash{},expected{};crypto_hash_sha256(hash.data(),image.data(),image.size());
        sodium_hex2bin(expected.data(),expected.size(),"83ac6c65003e034502a392703ded5c5bc5995b55b7d56a2706b15cd270ec28f5",64,nullptr,nullptr,nullptr);
        if(hash!=expected)throw std::runtime_error("MAX game data does not match this native build");
        try{audio_=std::make_unique<alpha::MaxAudioOutput>();audioSettings();audio_->pause(false);}catch(const std::exception &e){audio_.reset();menu_.notice(std::string("AUDIO DEVICE UNAVAILABLE: ")+e.what());}
        worker_=std::thread([this,data,image=std::move(image)]{
            alpha::gpu::coreRole(1,"MAX ordered game and sound");
            psp_threadman_set_host_enter([](void*){alpha::gpu::coreRole(1,"MAX ordered guest carrier");},nullptr);
            try{
                alpha::max::GraphicsBridge bridge([this](auto&& packet){graphics_.submit(std::move(packet));},[this](auto target){return graphics_.read(target);}
#ifdef ALPHA_MAX_NATIVE_LAYOUT
                    ,[]{return alpha_max_native_layout_wide()!=0;}
#endif
                );bridge.install();
                if(alpha_max_runtime_prepare(image.data(),image.size(),utf8(data/"files").c_str(),utf8(preferences_/"max").c_str()))fatal("Cannot prepare MAX game files or save file",0);
                psp_mem_set_fault_handler(memoryFault);psp_set_miss_handler(missing);
                psp_threadman_set_clock([](void *p){return static_cast<alpha::MaxClock*>(p)->microseconds();},&clock_);
                std::fprintf(stderr,"MAX_CLOCK shared_monotonic=true pause_aware=true summed_thread_delays=false\n");
                if(audio_)audio_->attach();psp_call_from_host(0x08804000u);
                while(!stop_)psp_threadman_yield();
                psp_threadman_set_clock(nullptr,nullptr);
                if(alpha_max_runtime_shutdown())fatal("Cannot stop MAX guest threads",0);
                if(audio_)audio_->detach();psp_threadman_set_host_enter(nullptr,nullptr);
            }catch(const std::exception& e){fatal(e.what(),0);}
            workerDone_=true;
        });
    }
    void controller(){
        const auto host=controls_.load();uint32_t buttons=host&0xffff;uint64_t frame=psp_display_vblanks();
        alpha::crash::step("native MAX frame",frame,alpha::crash::guestPC,buttons);
        for(const auto &event:script){if(event.frame>frame)break;buttons=event.buttons;}
        psp_ctrl_set(buttons,uint8_t(host>>16),uint8_t(host>>24));
    }
    void commit(){
        if(!psp_display_framebuffer()||stop_)return;
        bootFrame_=alpha_max_video_startup_hidden()!=0;
        originalWide_=alpha_max_video_original_wide()!=0;
#ifdef ALPHA_MAX_NATIVE_LAYOUT
        frameWide_=alpha_max_native_layout_wide()!=0;
#endif
        psp_render_current()->finish();
        if(auto start=workerResumeNs_.load()){buildNs_+=clock_.microseconds()*1000-start;++buildCount_;}
        guestTimeUs_=psp_threadman_vtime_us();
        frameNumber_=psp_display_vblanks();uint64_t sequence;
        {std::lock_guard lock(frameMutex_);sequence=published_.fetch_add(1)+1;}frameWake_.notify_all();
        alpha::max::waitForHost([&]{std::unique_lock lock(frameMutex_);frameWake_.wait(lock,[&]{return stop_||released_>=sequence;});});
        // A queued aspect change belongs to the next frame's geometry. The
        // published frame retains the aspect used while it was constructed.
        int request=wideRequest_.exchange(-1);if(request>=0)alpha_max_video_set_original_wide(request);
        originalWide_=alpha_max_video_original_wide()!=0;
    }
    void checkHostControls(){
        // The display caller is parked while audio carriers retain CPU access.
        // These UI-only checks do not access the guest register file.
        if(published_.load()<=released_)throw std::runtime_error("MAX controls check requires a parked frame");
        const auto saved=settings_;unsigned checks=0;
        auto persisted=[&]{std::ifstream f(preferences_/"max-settings.ini",std::ios::binary);std::string text((std::istreambuf_iterator<char>(f)),{});if(alpha::PresentationOptions::decode(text)!=settings_)throw std::runtime_error("MAX preferences differ");++checks;};
        menu_.open(true,"video");menu_.select(2);for(unsigned i=0;i<5;++i){menu_.key(Key::Right);persisted();draw();++checks;}
        menu_.open(true,"audio");menu_.select(0);menu_.key(Key::Left);persisted();menu_.select(1);menu_.key(Key::Right);persisted();menu_.select(2);menu_.key(Key::Right);persisted();
        settings_=saved;audioSettings();save();persisted();menu_.close(true);
        std::fprintf(stderr,"MAX_HOST_CONTROLS %u checks; GPU filters, audio and persisted restoration; display caller parked, audio carriers available\n",checks);
    }
    void run(uint64_t stopWaits,const fs::path &capture,std::string_view captureMenu,bool checkControls){
        auto previous=SDL_GetTicksNS();pacing_.reset(previous);const bool fast=!capture.empty();
        while(running_){
            auto now=SDL_GetTicksNS();events(std::min((now-previous)/1e9,.1));previous=now;drainGraphics();now=SDL_GetTicksNS();
            if(menu_.is_open()){pacing_.reset(now);fpsStart_=fpsFrames_=0;measuredFps_=0;
                buildNs_=buildCount_=0;submitNs_=readbackNs_=presentNs_=packetCount_=primitiveCount_=readbackCount_=0;}
            const auto sequence=published_.load();bool fresh=false;
            if(!menu_.is_open()&&sequence>consumed_&&(fast||bootFrame_.load()||pacing_.ready(now))){
                drainGraphics();consumed_=sequence;fresh=true;
                // Skip presentation waits only while the native boot loader is hidden.
                if(bootFrame_.load())pacing_.reset(now);else pacing_.released(now);
            }
            now=SDL_GetTicksNS();
            const bool terminal=fresh&&stopWaits&&frameNumber_.load()>=stopWaits;
            const bool visible=!bootFrame_.load()||menu_.is_open();
            if(!fast&&visible&&pacing_.needsPresent(fresh,menu_.is_open(),redraw_,now)){
                alpha::max::presentCompletedFrame(fresh&&!terminal,[this]{draw();},[this]{releaseFrame(consumed_);},[this]{auto start=SDL_GetTicksNS();if(!SDL_RenderPresent(renderer_))throw std::runtime_error(SDL_GetError());presentNs_+=SDL_GetTicksNS()-start;});
                redraw_=false;pacing_.presented(SDL_GetTicksNS());if(fresh)++gamePresents_;else ++uiPresents_;
            }else if(fresh&&!terminal&&(fast||!visible))releaseFrame(consumed_);
            if(fresh){
                now=SDL_GetTicksNS();
                if(!fpsStart_)fpsStart_=now;else if(++fpsFrames_&&now-fpsStart_>=1000000000ull){
                    measuredFps_=double(fpsFrames_)*1e9/double(now-fpsStart_);
                    auto built=buildCount_.exchange(0),buildTime=buildNs_.exchange(0);
                    uint32_t queued=0;if(audio_)for(unsigned channel=0;channel<8;++channel){int bytes=SDL_GetAudioStreamQueued(audio_->stream(channel));if(bytes>0)queued=std::max(queued,uint32_t(bytes)/4);}
                    std::fprintf(stderr,"MAX_PERF waits=%llu fps=%.3f game_build_ms=%.3f gpu_submit_cpu_ms=%.3f gpu_readback_cpu_ms=%.3f present_cpu_ms=%.3f packets=%llu primitives=%llu readbacks=%llu max_audio_queued_frames=%u game_clock_us=%llu game_presents=%llu ui_presents=%llu missed_host_slots=%llu\n",
                        (unsigned long long)frameNumber_.load(),measuredFps_,built?double(buildTime)/built/1e6:0,double(submitNs_)/fpsFrames_/1e6,double(readbackNs_)/fpsFrames_/1e6,double(presentNs_)/fpsFrames_/1e6,
                        (unsigned long long)packetCount_,(unsigned long long)primitiveCount_,(unsigned long long)readbackCount_,queued,(unsigned long long)guestTimeUs_.load(),(unsigned long long)gamePresents_,(unsigned long long)uiPresents_,(unsigned long long)pacing_.missedSlots());
                    submitNs_=readbackNs_=presentNs_=packetCount_=primitiveCount_=readbackCount_=0;fpsStart_=now;fpsFrames_=0;
                }
                if(terminal)break; // Preserve the parked final image for capture/UI checks.
            }
            if(!fast){
                const auto clock=SDL_GetTicksNS(),due=pacing_.deadline();
                if(!bootFrame_.load()&&!menu_.is_open()&&published_.load()>consumed_&&due>clock){SDL_DelayPrecise(due-clock);continue;}
                const auto delay=due>clock?std::min<uint64_t>(1000000,due-clock):1000000;
                std::unique_lock lock(frameMutex_);frameWake_.wait_for(lock,std::chrono::nanoseconds(delay),[&]{return stop_||graphics_.pending()||(!menu_.is_open()&&published_.load()>consumed_&&(bootFrame_.load()||pacing_.ready(SDL_GetTicksNS())));});
            }
        }
        if(checkControls)checkHostControls();
        if(!capture.empty()){
            if(!captureMenu.empty())menu_.open(true,std::string(captureMenu));draw();
            SDL_Surface *surface=SDL_RenderReadPixels(renderer_,nullptr);if(!surface)throw std::runtime_error(SDL_GetError());
            bool saved=SDL_SaveBMP(surface,utf8(capture).c_str());SDL_DestroySurface(surface);if(!saved)throw std::runtime_error(SDL_GetError());
        }
        uint64_t atracCalls,atracSamples,atracNonzero;alpha_max_atrac_stats(&atracCalls,&atracSamples,&atracNonzero);
        std::fprintf(stderr,"MAX_DESKTOP frames=%llu waits=%llu entries=%llu hle=%llu missing=%llu bad_memory=%llu source=384x224 backend=Direct3D11 target_hz=59.637405 internal_bilinear=off audio_blocks=%llu audio_frames=%llu audio_nonzero=%llu atrac_calls=%llu atrac_samples=%llu\n",
            (unsigned long long)consumed_,(unsigned long long)frameNumber_.load(),(unsigned long long)nativeEntries,(unsigned long long)hleCalls,
            (unsigned long long)psp_dispatch_misses(),(unsigned long long)psp_mem_bad_access,(unsigned long long)(audio_?audio_->blocks():0),
            (unsigned long long)(audio_?audio_->frames():0),(unsigned long long)(audio_?audio_->nonzero():0),
            (unsigned long long)atracCalls,(unsigned long long)atracSamples);
    }
};
Desktop *desktop;
}
extern "C" void __real_psp_hle_call(uint32_t);
extern "C" void __real_psp_trace_enter(uint32_t);
extern "C" void __wrap_psp_trace_enter(uint32_t address){
    __real_psp_trace_enter(address);alpha_max_video_startup_step(address);++nativeEntries;alpha::crash::guestPC=address;
}
extern "C" void __wrap_psp_unimplemented(uint32_t address,const char *){fatal("unsupported instruction",address);}
extern "C" void __wrap_psp_syscall(uint32_t address){fatal("unresolved syscall",address);}
extern "C" void __wrap_psp_hle_call(uint32_t nid){
    if(nid==0x1F803938u&&desktop)desktop->controller();
    if(!psp_hle_name(nid)){
        int count;const psp_hle_entry *list=psp_hle_entries(&count);bool found=false;
        for(int i=0;i<count;++i)if(list[i].nid==nid){found=true;break;}
        if(!found)fatal("missing firmware",nid);
    }
    ++hleCalls;auto before=psp_hle_unimplemented_calls();__real_psp_hle_call(nid);
    if(before!=psp_hle_unimplemented_calls())fatal("unimplemented firmware",nid);
    if(nid==0x289D82FEu&&desktop)desktop->commit();
}
int main(int argc,char **argv)try{
    alpha::crash::initialize(argc?argv[0]:"AlphaMax","AlphaMax");alpha::crash::select("max","native startup");
    fs::path data="data/max",capture,input;uint64_t frames=0;std::string captureMenu;bool checkControls=false;
    for(int i=1;i<argc;++i){std::string a=argv[i];if(a=="--data"&&i+1<argc)data=fs::u8path(argv[++i]);else if(a=="--capture"&&i+1<argc)capture=fs::u8path(argv[++i]);else if(a=="--frames"&&i+1<argc)frames=std::stoull(argv[++i]);else if(a=="--script"&&i+1<argc)input=fs::u8path(argv[++i]);else if(a=="--menu-page"&&i+1<argc)captureMenu=argv[++i];else if(a=="--check-host-controls")checkControls=true;else throw std::runtime_error("Invalid MAX command-line option");}
    if(!capture.empty()&&!frames)throw std::runtime_error("A bounded MAX capture requires --frames");
    if(!input.empty()){std::ifstream f(input);uint64_t frame;uint32_t buttons;while(f>>std::dec>>frame>>std::hex>>buttons){if(script.size()>=128||(!script.empty()&&frame<script.back().frame))throw std::runtime_error("Invalid MAX input script");script.push_back({frame,buttons});}if(!f.eof())throw std::runtime_error("Cannot read MAX input script");}
    SDL_SetMainReady();if(sodium_init()<0||!SDL_Init(SDL_INIT_VIDEO|SDL_INIT_AUDIO|SDL_INIT_GAMEPAD))throw std::runtime_error(SDL_GetError());
    SDL_Window *window=SDL_CreateWindow(alpha::shell::title,1920,1080,SDL_WINDOW_RESIZABLE);if(!window)throw std::runtime_error(SDL_GetError());SDL_SetWindowMinimumSize(window,640,360);
    alpha::gpu::coreRole(0,"MAX window and GPU submission");
    SDL_Renderer *renderer=SDL_CreateRenderer(window,"direct3d11");if(!renderer)throw std::runtime_error(SDL_GetError());
    {Desktop app(window,renderer);desktop=&app;app.prepare(fs::absolute(data));app.run(frames,capture,captureMenu,checkControls);desktop=nullptr;}
    SDL_DestroyRenderer(renderer);SDL_DestroyWindow(window);SDL_Quit();alpha::crash::finish();return 0;
}catch(const std::exception &e){alpha::crash::report(e.what());std::cerr<<e.what()<<'\n';return 2;}
