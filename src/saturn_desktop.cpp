#include "window_shortcut.h"
#include "display_prefs.h"
#include "exit_game_prompt.h"
#include "saturn/core_budget.h"
// Native Saturn desktop host. Guest CPU execution stays on its owning worker.
#define SDL_MAIN_HANDLED
#include "build_version.h"
#include "saturn/session.h"
#include "menu_brand.h"
#include "bezel_art.h"
#ifdef ALPHA_SATURN_D3D11
#include "saturn/d3d11_video.h"
#include "saturn/d3d11_selftest.h"
#include "saturn/present_gate.h"
#endif
#include "saturn/controls.h"
#include "saturn_game_path.h"
#include "control_catalog.h"
#include "crash_report.h"
#include "presentation_options.h"
#include "anthology_timing.h"
#include "saturn/startup_trace.h"
#include "video_viewport.h"
#include "../third_party/RecompHostKit/include/recomp_hostkit/overlay_sdl.hpp"
#include "../third_party/RecompHostKit/include/recomp_hostkit/presentation.hpp"
#include <SDL3/SDL_main.h>
#include <sodium.h>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <iostream>
namespace {
namespace fs=std::filesystem;
using namespace rhk::ui;
struct Options {
    fs::path disc,preferences,capture,script;
    std::uint64_t stopCycles=0;
    bool fast=false,menu=false,forceGpuCheck=false;
#ifdef ALPHA_SATURN_DISC_EDITION
    bool english=false;
#else
    bool english=true;
#endif
};
Theme theme(){Theme t;t.brand_title=ALPHA_COLLECTION_TITLE;t.brand_subtitle="SEGA SATURN";return t;}
class Desktop {
    SDL_Window* window_;SDL_Renderer* renderer_;
#ifndef ALPHA_SATURN_DISC_EDITION
    alpha::MenuBrand brand_;
#endif
    alpha::BezelArt bezel_;
    SdlOverlay overlay_;std::uint64_t startupPaint_=0;bool startupImage_=false;
#ifdef ALPHA_SATURN_D3D11
    alpha::saturn::D3D11Video presentation_;
#else
    rhk::Presentation presentation_;
#endif
    InputMapper input_{alpha::controlActions()};
    Menu menu_{[this](auto id){return page(id);},theme()};
    alpha::PresentationOptions settings_;
    bool english_=true;
    bool maxMeter_=false;
    fs::path preferences_;
    std::unique_ptr<alpha::saturn::Session> session_;
    SDL_AudioStream* audio_=nullptr;
    bool audioPaused_=false;
    bool running_=true,block_=false,sync_=false,stopping_=false,screenshotRequested_=false;
    unsigned player_=0;
    std::uint64_t generation_=0;
    std::uint64_t diagnosticStart_=0,diagnosticFrames_=0;
    std::uint64_t fpsStart_=0,fpsFrames_=0;double measuredFps_=0;bool showFps_=true;
    std::array<char,65> canvasHash_{};
    int frameWidth_=512,frameHeight_=224;
    alpha::saturn::Snapshot current_;
    bool screenshot(const fs::path& path,bool startup=false){
        std::error_code error;fs::create_directories(path.parent_path(),error);if(error)return false;
        auto* surface=SDL_RenderReadPixels(renderer_,nullptr);if(!surface){std::fprintf(stderr,"SATURN_SCREENSHOT failed=%s\n",SDL_GetError());return false;}
        const auto name=path.u8string();bool ok=SDL_SaveBMP(surface,reinterpret_cast<const char*>(name.c_str()));SDL_DestroySurface(surface);
        std::fprintf(stderr,"SATURN_SCREENSHOT file=%s saved=%d startup=%d field=%llu\n",path.filename().string().c_str(),int(ok),int(startup),startup?0ull:(unsigned long long)current_.machine.fields);return ok;
    }
    void startupProgress(unsigned percent,const char *label){
        const auto now=SDL_GetTicks();if(percent<100&&now-startupPaint_<16)return;startupPaint_=now;
        SDL_PumpEvents();if(!SDL_SetRenderDrawColor(renderer_,12,14,20,255)||!SDL_RenderClear(renderer_))throw std::runtime_error(SDL_GetError());
        overlay_.canvas([percent,label,now](auto& painter){painter.text("PREPARING GAME",560,430,0xffffffff);painter.text(label,560,510,0xd5dbe5ff,true);painter.text(std::to_string(percent)+"%",1280,510,0xffffffff,true);painter.rect(560,570,800,8,0x303744ff);painter.rect(560,570,float(8*std::min(percent,100u)),8,0xffffffff);float motion=float((now/12)%780);painter.rect(560+motion,600,20,2,0x7c8c9fff);});
#ifdef ALPHA_SATURN_GPU_DIAGNOSTIC
        if(!startupImage_&&percent>=18&&percent<100)startupImage_=screenshot(alpha::crash::currentPath.parent_path()/"Saturn_First_Run_Progress.bmp",true);
#endif
        if(!SDL_RenderPresent(renderer_))throw std::runtime_error(SDL_GetError());
    }
    Row action(std::string id,std::string name,std::function<void()> fn){Row r;r.id=std::move(id);r.label=std::move(name);r.activate=[this,fn]{try{fn();}catch(const std::exception& e){menu_.notice(e.what());}};return r;}
    Row choice(std::string id,std::string name,std::function<std::string()> value,std::function<void(int)> fn){auto r=action(std::move(id),std::move(name),[fn]{fn(1);});r.kind=Kind::Choice;r.value=std::move(value);r.adjust=[this,fn](int d){try{fn(d);}catch(const std::exception& e){menu_.notice(e.what());}};return r;}
    void save(){settings_.mono=false;std::string error;if(!atomic_write(preferences_/"saturn-settings.ini",settings_.encode(),error))throw std::runtime_error(error);}
    void gain(){if(audio_&&!SDL_SetAudioStreamGain(audio_,settings_.muted?0:settings_.volume/100.0f))throw std::runtime_error(SDL_GetError());}
    alpha::shell::FullscreenShortcut fullscreenShortcut_;
    void fullscreen(){const bool value=!settings_.fullscreen;if(!SDL_SetWindowFullscreen(window_,value))throw std::runtime_error(SDL_GetError());settings_.fullscreen=value;save();}
    void screen(){settings_.original=!settings_.original;session_->screen(settings_.original?384:512);save();}
    void powerMeter(){
        const bool next=!maxMeter_;
        std::string error;
        if(!atomic_write(preferences_/"saturn-power-meter.ini",next?"max\n":"saturn\n",error))
            throw std::runtime_error(error);
        maxMeter_=next;
        session_->maxMeter(next);
    }
    void controlsSave(){std::string error;if(!input_.save(preferences_/"controllers.ini",error))throw std::runtime_error(error);}
    alpha::DisplayPrefs display_;
    Page page(std::string_view id){
        if(id=="filters")return display_.page(menu_,[this]{settings_.integerPixels=false;if(!settings_.original)screen();else save();},!settings_.original);

        if(id==alpha::exitGamePageId)return alpha::exitGamePage(menu_,[this]{stop();});
        Page p;
        if(id=="root"||id=="pause"){
            p.root=true;p.title=ALPHA_COLLECTION_TITLE;
            p.description=english_?"STREET FIGHTER ALPHA 3 / SEGA SATURN":"STREET FIGHTER ZERO 3 / SEGA SATURN";
            p.rows={action("resume","RESUME",[this]{menu_.close();}),action("video","VIDEO OPTIONS",[this]{menu_.navigate("video");}),action("enhanced","ENHANCED OPTION",[this]{menu_.navigate("enhanced");}),action("audio","AUDIO OPTIONS",[this]{menu_.navigate("audio");}),action("controls","CONTROLS",[this]{menu_.navigate("controls");}),action("exit","RETURN TO GAME SELECT",[this]{alpha::requestGameExit(menu_);})};
        }else if(id=="enhanced"){
            p.title="ENHANCED OPTION";
            p.rows.push_back(choice("power-meter","POWER METER",[this]{return maxMeter_?"ALPHA 3 MAX":"SATURN";},[this](int){powerMeter();}));
        }else if(id=="video"){
            p.title="VIDEO OPTIONS";p.description="NATIVE CANVAS / USER CONTROLLED FILTERING";
            p.rows.push_back(choice("screen","SCREEN FORMAT",[this]{return settings_.original?"4:3 / 384 x 224":"16:9 / 512 x 224";},[this](int){display_.clearFill();screen();}));
            p.rows.push_back(choice("integer","INTEGER PIXELS",[this]{return settings_.integerPixels?"ON":"OFF";},[this](int){display_.clearFill();settings_.integerPixels=!settings_.integerPixels;save();}));
            p.rows.push_back(alpha::DisplayPrefs::link(menu_));
            p.rows.push_back(choice("fullscreen","FULLSCREEN",[this]{return settings_.fullscreen?"ON":"OFF";},[this](int){fullscreen();}));
            p.rows.push_back(choice("fps","FPS COUNTER / F10",[this]{return showFps_?"ON":"OFF";},[this](int){showFps_=!showFps_;}));
            auto sync=choice("vsync","VSYNC",[this]{return sync_?(settings_.vsync?"ON":"OFF"):"UNAVAILABLE";},[this](int){if(!SDL_SetRenderVSync(renderer_,!settings_.vsync))throw std::runtime_error(SDL_GetError());settings_.vsync=!settings_.vsync;save();});sync.enabled=[this]{return sync_;};p.rows.push_back(sync);
            p.rows.push_back(choice("bezel","BEZEL ART",[this]{return settings_.bezel?"ON":"OFF";},[this](int){settings_.bezel=!settings_.bezel;save();}));
            alpha::DisplayPrefs::guard(p.rows.back(),display_.allowArt(!settings_.original));
        }else if(id=="audio"){
            p.title="AUDIO OPTIONS";p.description=audio_?"44.1 KHZ / STEREO":"NO AUDIO OUTPUT DEVICE";
            p.rows.push_back(choice("volume","MASTER VOLUME",[this]{return std::to_string(settings_.volume)+"%";},[this](int d){settings_.volume=std::clamp(int(settings_.volume)+(d<0?-5:5),0,100);gain();save();}));
            p.rows.push_back(choice("mute","MUTE",[this]{return settings_.muted?"ON":"OFF";},[this](int){settings_.muted=!settings_.muted;gain();save();}));
        }else if(id=="controls"){
            p.title="CONTROLS";
            p.rows.push_back(choice("player","PLAYER",[this]{return player_?"P2":"P1";},[this](int){player_^=1;}));
            p.rows.push_back(choice("device","CONTROLLER",[this]{return input_.device_name(player_);},[this](int d){auto devices=input_.devices();if(devices.empty())return;auto current=input_.device(player_);unsigned i=0;for(unsigned n=0;n<devices.size();++n)if(current&&devices[n].id==SDL_GetGamepadID(current))i=n;input_.select_device(player_,devices[(i+devices.size()+(d<0?-1:1))%devices.size()].id);}));
            p.rows.push_back(action("keyboard","KEYBOARD MAPPING",[this]{menu_.navigate("keyboard");}));p.rows.push_back(action("gamepad","CONTROLLER MAPPING",[this]{menu_.navigate("gamepad");}));
            p.rows.push_back(action("defaults","RESTORE CONTROL DEFAULTS",[this]{input_.reset();controlsSave();}));
        }else if(id=="keyboard"||id=="gamepad"){
            const bool keyboard=id=="keyboard";p.title=(player_?"P2 ":"P1 ")+std::string(keyboard?"KEYBOARD MAPPING":"CONTROLLER MAPPING");
            for(unsigned i=0;i<input_.count();++i){if(i==11)continue;auto r=action(std::to_string(i),input_.action(i).name,[this,i,keyboard]{input_.capture(keyboard?Capture::Keyboard:Capture::Gamepad,player_,i);});r.kind=Kind::Choice;r.value=[this,i,keyboard]{return keyboard?std::string(SDL_GetScancodeName(input_.key(player_,i))):input_.label(input_.binding(player_,i));};p.rows.push_back(r);}
        }
        return p;
    }
    void stop(){if(!stopping_){stopping_=true;session_->stop();menu_.close();}}
    void events(double dt){
        bool before=menu_.is_open();SDL_Event e;
        while(SDL_PollEvent(&e)){
            if(fullscreenShortcut_.handle(e,[&]{fullscreen();}))continue;
            if(e.type==SDL_EVENT_QUIT){if(!stopping_)alpha::requestGameExit(menu_);continue;}
            auto mapped=input_.event(e);
            if(e.type==SDL_EVENT_WINDOW_FOCUS_LOST){
                // Dialogs and window setup queue focus events before the game
                // starts. A stale event must not pause the first native field.
                const bool ours=e.window.windowID==SDL_GetWindowID(window_);
                const bool unfocused=(SDL_GetWindowFlags(window_)&SDL_WINDOW_INPUT_FOCUS)==0;
                if(ours&&unfocused&&generation_>0&&!stopping_&&!menu_.is_open()){std::fprintf(stderr,"SATURN_AUTO_PAUSE focus_lost generation=%llu\n",(unsigned long long)generation_);menu_.open(false,"pause");}
                continue;
            }
            if(mapped==rhk::ui::InputEvent::Changed){controlsSave();menu_.notice("BINDING SAVED");continue;}
            if(mapped==rhk::ui::InputEvent::Capturing||mapped==rhk::ui::InputEvent::Cancelled){menu_.notice(input_.notice());continue;}
            if(e.type==SDL_EVENT_KEY_DOWN&&!e.key.repeat&&e.key.scancode==SDL_SCANCODE_F11){fullscreen();continue;}
            if(e.type==SDL_EVENT_KEY_DOWN&&!e.key.repeat&&e.key.scancode==SDL_SCANCODE_F12){screenshotRequested_=true;continue;}
            if(e.type==SDL_EVENT_KEY_DOWN&&!e.key.repeat&&e.key.scancode==SDL_SCANCODE_F10){showFps_=!showFps_;continue;}
            if(!menu_.is_open()&&e.type==SDL_EVENT_KEY_DOWN&&e.key.scancode==SDL_SCANCODE_ESCAPE){menu_.open(false,"pause");continue;}
            overlay_.event(e,menu_);
        }
        overlay_.update(dt,menu_);if(before&&!menu_.is_open())block_=true;
        auto p1=input_.sample(0),p2=input_.sample(1);if(block_){if(!(p1|p2))block_=false;p1=p2=0;}
        const bool paused=menu_.is_open();session_->pause(paused);session_->controls(paused?0:alpha::saturn::buttons(p1),paused?0:alpha::saturn::buttons(p2));
        if(audio_&&paused!=audioPaused_){
            if(!(paused?SDL_PauseAudioStreamDevice(audio_):SDL_ResumeAudioStreamDevice(audio_)))
                throw std::runtime_error(SDL_GetError());
            audioPaused_=paused;
        }
    }
    void draw(){
        int w,h;if(!SDL_GetRenderOutputSize(renderer_,&w,&h))throw std::runtime_error(SDL_GetError());
        if(!SDL_SetRenderDrawColor(renderer_,0,0,0,255)||!SDL_RenderClear(renderer_))throw std::runtime_error(SDL_GetError());
        // A requested change is applied by the worker at a field boundary.
        // Keep the displayed image's aspect until its matching layout arrives.
        auto mode=settings_.integerPixels?alpha::DisplayMode::IntegerPixels:frameWidth_==384?alpha::DisplayMode::Authentic:alpha::DisplayMode::Wide;
        int effectiveWidth=frameWidth_;
#ifdef ALPHA_SATURN_D3D11
        if(presentation_.rasterIntro()){mode=alpha::DisplayMode::Authentic;effectiveWidth=384;}
#endif
        auto v=alpha::VideoViewport(w,h,effectiveWidth,frameHeight_,mode);
        v=display_.view(v,w,h,!settings_.original);

#ifdef ALPHA_SATURN_D3D11
        presentation_.draw({float(v.x),float(v.y),float(v.width),float(v.height)},display_.flags);
#else
        presentation_.draw({0,0,float(frameWidth_),float(frameHeight_)},{float(v.x),float(v.y),float(v.width),float(v.height)},display_.flags);
#endif
        if(settings_.bezel&&!menu_.active()&&display_.allowArt(!settings_.original)&&frameWidth_==384)bezel_.draw(renderer_,w,h,v);
        if(menu_.active())overlay_.draw(menu_);
        if(showFps_&&!menu_.active())overlay_.canvas([this](auto& painter){char label[48];if(measuredFps_>0)std::snprintf(label,sizeof(label),"%.2f FPS",measuredFps_);else std::snprintf(label,sizeof(label),"-- FPS");painter.rect(1740,16,160,40,0x10141cce);painter.text(label,1754,20,0xffffffff,true);});
        if(current_.saving||stopping_)overlay_.canvas([this](auto& painter){if((SDL_GetTicks()/400)%2||stopping_)painter.text("Please do not turn off your system while the save access indicator is blinking.",42,1016,0xffffffff,true);});
    }
public:
    Desktop(SDL_Window* window,SDL_Renderer* renderer,const Options& options):window_(window),renderer_(renderer),
#ifndef ALPHA_SATURN_DISC_EDITION
      brand_(renderer),
#endif
      overlay_(renderer),presentation_(renderer
#ifdef ALPHA_SATURN_D3D11
      ,[this](unsigned value,const char *label){startupProgress(value,label);}
#endif
    ){
        alpha::saturn::startup::mainStage("desktop construction");
#ifndef ALPHA_SATURN_DISC_EDITION
        overlay_.set_brand(brand_.texture());
#endif
        english_=options.english;
        preferences_=options.preferences;
        std::ifstream meter(preferences_/"saturn-power-meter.ini");
        std::string meterStyle;
        if(meter>>meterStyle)maxMeter_=meterStyle=="max";
        if(preferences_.empty()){char* p=SDL_GetPrefPath("NativeRecomp","AlphaAnthology");if(!p)throw std::runtime_error(SDL_GetError());preferences_=fs::u8path(p);SDL_free(p);}
#ifdef ALPHA_SATURN_D3D11
        alpha::saturn::gpuSelfTest(presentation_,alpha::crash::currentPath.empty()?preferences_/"logs/saturn-gpu-selftest.json":alpha::crash::currentPath.parent_path()/"saturn-gpu-selftest.json",options.forceGpuCheck);
        presentation_.enableProfiling();
#endif
        alpha::saturn::startup::mainStage("controller preferences");std::string error;input_.load(preferences_/"controllers.ini",error);
        std::ifstream file(preferences_/"saturn-settings.ini",std::ios::binary|std::ios::ate);
        display_.load(preferences_,"saturn",settings_.filter);
        if(file){if(file.tellg()<0||file.tellg()>4096)throw std::runtime_error("Invalid Saturn preferences");std::string text(std::size_t(file.tellg()),'\0');file.seekg(0);file.read(text.data(),text.size());if(!file)throw std::runtime_error("Cannot read Saturn preferences");settings_=alpha::PresentationOptions::decode(text);}
        settings_.mono=false;frameWidth_=settings_.original?384:512;
        alpha::saturn::startup::mainStage("window configuration");if(!SDL_SetWindowSize(window_,settings_.windowWidth,settings_.windowHeight))throw std::runtime_error(SDL_GetError());
        if(settings_.fullscreen&&!SDL_SetWindowFullscreen(window_,true))throw std::runtime_error(SDL_GetError());sync_=SDL_SetRenderVSync(renderer_,settings_.vsync);
#ifndef ALPHA_SATURN_D3D11
        std::vector<std::uint32_t> black(std::size_t(frameWidth_)*224,0xff000000);presentation_.upload(black,frameWidth_,224);
#endif
        alpha::saturn::startup::mainStage("audio device open");SDL_AudioSpec spec{SDL_AUDIO_S16,2,44100};audio_=SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK,&spec,nullptr,nullptr);
        if(audio_){if(!SDL_SetAudioStreamFrequencyRatio(audio_,float(alpha::gameRateHz/(28636360.0/(1820.0*263.0)))))throw std::runtime_error(SDL_GetError());gain();if(!SDL_ResumeAudioStreamDevice(audio_))throw std::runtime_error(SDL_GetError());}else menu_.notice("NO AUDIO OUTPUT DEVICE AVAILABLE");
        alpha::saturn::SessionConfig config;config.disc=options.disc;config.save=preferences_/"saturn/zero3.bup";config.width=frameWidth_;config.paced=!options.fast;config.stopCycles=options.stopCycles;config.startPaused=options.menu;config.maxMeter=maxMeter_;
        if(options.english){config.translation=fs::u8path(SDL_GetBasePath())/"data/saturn/english-3.0b.apatch";config.translationCache=preferences_/"saturn/verified-English-3.0b.cache";config.save=preferences_/"saturn/zero3-english.bup";}
        if(!options.script.empty()){
            std::ifstream f(options.script);if(!f)throw std::runtime_error("Cannot open Saturn input script");std::string line;std::uint16_t pads[2]{};
            while(std::getline(f,line)){if(line.empty()||line[0]=='#')continue;std::istringstream row(line);std::uint64_t cycle;unsigned port,buttons;if(!(row>>cycle>>port>>std::hex>>buttons)||port>1||buttons>65535||(buttons&0x0700))throw std::runtime_error("Invalid Saturn input script");pads[port]=std::uint16_t(buttons);config.script.push_back({cycle,pads[0],pads[1]});}
        }
        if(audio_&&!options.fast){
            config.audioHasRoom=[this]{
                const int queued=SDL_GetAudioStreamQueued(audio_);if(queued<0)throw std::runtime_error(SDL_GetError());
#ifdef ALPHA_SATURN_GPU_DIAGNOSTIC
                static unsigned audioReports=0;if(++audioReports%300u==0)std::fprintf(stderr,"SATURN_AUDIO_DEVICE queued_ms=%.3f stereo_hz=44100 channels=2\n",double(queued)*1000.0/(44100.0*4.0));
#endif
                // Wait before simulating another field when four fields of
                // stereo are queued. Previously queued cues keep playing.
                return queued<44100*4*4/60;
            };
            config.audio=[this](const std::int16_t* data,std::size_t frames){
                if(!SDL_PutAudioStreamData(audio_,data,int(frames*4)))throw std::runtime_error(SDL_GetError());
            };
        }
        alpha::saturn::startup::mainStage("native worker start");session_=std::make_unique<alpha::saturn::Session>(std::move(config));if(options.menu)menu_.open(false,"pause");
    }
    ~Desktop(){session_.reset();if(audio_)SDL_DestroyAudioStream(audio_);}
    int run(const Options& options){
        auto last=SDL_GetTicksNS();
        alpha::saturn::PresentGate presentGate;
        while(running_){alpha::saturn::startup::mainStage("desktop events");auto now=SDL_GetTicksNS();events(std::min((now-last)/1e9,0.05));last=now;
            current_=session_->snapshot(generation_);if(!current_.error.empty())throw std::runtime_error(current_.error);
            if(current_.preparing&&!current_.done){startupProgress(current_.preparationProgress,current_.preparationLabel.c_str());SDL_DelayNS(2000000);continue;}
#ifdef ALPHA_SATURN_D3D11
            bool hiddenGpu=false,newGpuImage=false;
            if(auto job=session_->gpuJob()){
                hiddenGpu=!job->frame.present;
                try{presentation_.submit(job->frame);if(job->frame.present){newGpuImage=true;frameWidth_=int(job->frame.width);frameHeight_=int(job->frame.height);
                    auto stamp=SDL_GetTicksNS();if(!diagnosticStart_)diagnosticStart_=stamp;
                    else if(++diagnosticFrames_>=300){std::fprintf(stderr,"DIRECT3D_CADENCE native_submissions_hz=%.6f target_hz=%.6f frames=%llu field=%llu gpu_kernel_time_measured=false\n",double(diagnosticFrames_)*1e9/double(stamp-diagnosticStart_),alpha::gameRateHz,(unsigned long long)diagnosticFrames_,(unsigned long long)job->frame.field);diagnosticStart_=stamp;diagnosticFrames_=0;}
                    if(!fpsStart_)fpsStart_=stamp;else if(++fpsFrames_&&stamp-fpsStart_>=1000000000ull){measuredFps_=double(fpsFrames_)*1e9/double(stamp-fpsStart_);fpsStart_=stamp;fpsFrames_=0;}
                }}
                catch(const std::exception& e){session_->completeGpu(job,e.what());throw;}
                session_->completeGpu(job);
            }
            generation_=current_.generation;
            if(menu_.is_open()){diagnosticStart_=fpsStart_=0;diagnosticFrames_=fpsFrames_=0;measuredFps_=0;}
            if(hiddenGpu){SDL_DelayNS(100000);continue;}
            if(!presentGate.needed(newGpuImage,menu_.is_open()||current_.paused||screenshotRequested_,current_.done)){
                // The worker can post a job while we wait. Wake on that job,
                // without blocking its acknowledgment behind a stale VSync.
                session_->waitGpuWake(std::chrono::milliseconds(1));continue;
            }
#else
            if(!current_.pixels.empty()){frameWidth_=current_.width;frameHeight_=current_.height;generation_=current_.generation;presentation_.upload(current_.pixels,frameWidth_,frameHeight_);std::array<unsigned char,32> hash{};crypto_hash_sha256(hash.data(),reinterpret_cast<const unsigned char*>(current_.pixels.data()),current_.pixels.size()*4);sodium_bin2hex(canvasHash_.data(),canvasHash_.size(),hash.data(),hash.size());current_.pixels.clear();}
#endif
            draw();
            if(screenshotRequested_){auto stamp=std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::system_clock::now().time_since_epoch()).count();auto base=alpha::crash::currentPath.parent_path()/("Saturn_Screenshot_"+std::to_string(stamp));screenshot(fs::path(base.string()+".bmp"));
#ifdef ALPHA_SATURN_D3D11
                presentation_.captureFrame(fs::path(base.string()+".agpu"));
#endif
                screenshotRequested_=false;}
            if(current_.done){
#ifdef ALPHA_SATURN_D3D11
                if(!options.capture.empty()){auto pixels=presentation_.readback();if(!pixels.empty()){std::array<unsigned char,32> hash{};crypto_hash_sha256(hash.data(),reinterpret_cast<const unsigned char*>(pixels.data()),pixels.size()*4);sodium_bin2hex(canvasHash_.data(),canvasHash_.size(),hash.data(),hash.size());}}
#endif
                if(!options.capture.empty()){auto* surface=SDL_RenderReadPixels(renderer_,nullptr);if(!surface)throw std::runtime_error(SDL_GetError());auto path=options.capture.string();bool ok=SDL_SaveBMP(surface,path.c_str());SDL_DestroySurface(surface);if(!ok)throw std::runtime_error(SDL_GetError());}
                running_=false;
            }
            alpha::saturn::startup::mainStage("SDL presentation");const auto presentBegin=SDL_GetTicksNS();if(!SDL_RenderPresent(renderer_))throw std::runtime_error(SDL_GetError());
#ifdef ALPHA_SATURN_D3D11
            const auto presentNs=SDL_GetTicksNS()-presentBegin;if(presentNs>=25000000ull)std::fprintf(stderr,"SATURN_SCANOUT_SPIKE field=%llu scene_key=%08x wait_ms=%.6f vsync=%d\n",(unsigned long long)presentation_.frameField(),presentation_.sceneKey(),double(presentNs)/1e6,int(sync_&&settings_.vsync));
#endif
            if(options.fast||!sync_||!settings_.vsync){const auto elapsed=SDL_GetTicksNS()-now;const auto period=alpha::gameTimeNs(1);if(elapsed<period)SDL_DelayNS(period-elapsed);}
        }
        std::cout<<"{\"completed\":true,\"fields\":"<<current_.machine.fields<<",\"cycles\":"<<current_.machine.machine_cycles<<",\"width\":"<<frameWidth_<<",\"height\":"<<frameHeight_<<",\"presented_generations\":"<<generation_<<",\"canvas_sha256\":\""<<canvasHash_.data()<<"\",\"stereo\":true,\"default_bilinear\":false}\n";return 0;
    }
};
}
int main(int argc,char** argv){
    
    alpha::crash::initialize(argv[0],"AlphaSaturn");
    alpha::crash::select("Street Fighter Zero 3 (Saturn)","desktop startup");
#ifdef _WIN32
    {std::array<wchar_t,32768> executable{};const auto length=GetModuleFileNameW(nullptr,executable.data(),DWORD(executable.size()));if(length&&length<executable.size()){const auto path=fs::path(executable.data()).u8string();std::fprintf(stderr,"SATURN_EXECUTABLE path=%s\n",reinterpret_cast<const char*>(path.c_str()));}}
#endif
    alpha::saturn::coreRole(0,"window-and-direct3d-submission");
    SDL_SetMainReady();SDL_Window* window=nullptr;SDL_Renderer* renderer=nullptr;int result=1;
    std::unique_ptr<alpha::saturn::startup::Watchdog> watchdog;
    try{
        watchdog=std::make_unique<alpha::saturn::startup::Watchdog>();alpha::saturn::startup::mainStage("SDL initialization");
        Options options;
        for(int i=1;i<argc;++i){std::string arg=argv[i];auto value=[&]{if(++i==argc)throw std::runtime_error("Missing command argument");return argv[i];};
            if(arg=="--language"){std::string_view language=value();if(language=="english")options.english=true;else if(language=="japanese")options.english=false;else throw std::runtime_error("Saturn language must be English or Japanese");}else if(arg=="--game")options.disc=fs::u8path(value());else if(arg=="--preferences")options.preferences=fs::u8path(value());else if(arg=="--capture")options.capture=fs::u8path(value());else if(arg=="--script")options.script=fs::u8path(value());else if(arg=="--stop-cycles")options.stopCycles=std::stoull(value());else if(arg=="--fast")options.fast=true;else if(arg=="--gpu-selftest")options.forceGpuCheck=true;else if(arg=="--menu")options.menu=true;else throw std::runtime_error("Unknown Saturn command argument");}
        if(sodium_init()<0||!SDL_Init(SDL_INIT_VIDEO|SDL_INIT_AUDIO|SDL_INIT_GAMEPAD))throw std::runtime_error(SDL_GetError());
        if(options.preferences.empty()){
#ifdef ALPHA_SATURN_DISC_EDITION
            auto* path=SDL_GetPrefPath("NativeRecomp","AlphaAnthologyDiscEdition");
            if(!path)throw std::runtime_error(SDL_GetError());
            options.preferences=fs::u8path(path);SDL_free(path);
#else
            options.preferences=alpha::saturn::files::preferences();
#endif
        }
        options.preferences/="beta-01";
        const auto data=alpha::saturn::files::data();
        if(options.disc.empty()){
            options.disc=alpha::saturn::files::find(data,options.preferences);
            if(options.disc.empty()){alpha::saturn::startup::mainStage("game file dialog");auto selected=alpha::saturn::files::choose(nullptr,data,options.preferences);if(!selected){alpha::crash::finish();SDL_Quit();return 0;}options.disc=*selected;}
        }
#ifdef ALPHA_SATURN_DIAGNOSTIC_LABEL
        window=SDL_CreateWindow(alpha::shell::title,1920,1080,SDL_WINDOW_RESIZABLE);
#else
        window=SDL_CreateWindow(alpha::shell::title,1920,1080,SDL_WINDOW_RESIZABLE);
#endif
        if(!window)throw std::runtime_error(SDL_GetError());
#ifdef ALPHA_SATURN_D3D11
        renderer=SDL_CreateRenderer(window,"direct3d11");
#else
        renderer=SDL_CreateRenderer(window,nullptr);
#endif
        if(!renderer)throw std::runtime_error(SDL_GetError());
        {Desktop desktop(window,renderer,options);result=desktop.run(options);}
    }catch(const std::exception& e){alpha::crash::report(e.what());std::cerr<<"SATURN_DESKTOP_ERROR "<<e.what()<<'\n';alpha::saturn::startup::mainStage("error dialog");
#ifdef ALPHA_SATURN_DIAGNOSTIC_LABEL
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR,"Alpha Anthology / " ALPHA_SATURN_DIAGNOSTIC_LABEL,e.what(),window);
#else
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR,"Alpha Anthology",e.what(),window);
#endif
    }
    SDL_DestroyRenderer(renderer);SDL_DestroyWindow(window);SDL_Quit();if(!result)alpha::crash::finish();return result;
}
