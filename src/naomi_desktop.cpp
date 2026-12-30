#include "window_shortcut.h"
#include "display_prefs.h"
#include "naomi/bezel.h"
#define SDL_MAIN_HANDLED
#include "exit_game_prompt.h"
#include "naomi/build_version.h"
#include "naomi/session.h"
#include "naomi/d3d11_video.h"
#include "naomi/window_queue.h"
#include "naomi/presentation.h"
#include "naomi/vmu_files.h"
#include "naomi/vmu_storage.h"
#include "naomi/vmu_menu.h"
#include "gpu/core_budget.h"
#include "gpu/presentation_flags.h"
#include "menu_brand.h"
#include "launch_notice.h"
#include "control_catalog.h"
#include "crash_report.h"
#include "presentation_options.h"
#include "naomi/timing.h"
#include "naomi/frame_pacing.h"
#include "video_viewport.h"
#include "../third_party/RecompHostKit/include/recomp_hostkit/overlay_sdl.hpp"
#include "../third_party/RecompHostKit/include/recomp_hostkit/presentation.hpp"
#include <SDL3/SDL_main.h>
#include <sodium.h>
#include <atomic>
#include <condition_variable>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <sstream>
#include <thread>

namespace {
namespace fs=std::filesystem;using namespace rhk::ui;
Theme theme(){Theme t;t.brand_title="ALPHA ANTHOLOGY";t.brand_subtitle="STREET FIGHTER ZERO 3 UPPER / NAOMI";return t;}
std::string utf8(const fs::path& p){auto s=p.u8string();return {reinterpret_cast<const char*>(s.data()),s.size()};}
std::uint32_t controls(std::uint32_t bits){std::uint32_t out=0;constexpr unsigned shift[]={10,11,12,13,9,8,7,6,5,4,15,19};for(unsigned i=0;i<12;++i)if(bits&(1u<<i))out|=1u<<shift[i];return out;}
struct Event {std::uint64_t frame;std::uint32_t players[2];};
class Desktop {
    SDL_Window* window_;SDL_Renderer* renderer_;alpha::naomi::D3D11Video gpu_;alpha::naomi::WindowQueue graphics_;
    alpha::MenuBrand brand_;alpha::naomi::Bezel art_;SdlOverlay overlay_;InputMapper input_{alpha::controlActions()};Menu menu_{[this](auto id){return page(id);},theme()};
    fs::path preferences_,saveDirectory_;alpha::GameLanguage language_;alpha::naomi::NativePresentationOptions settings_=alpha::naomi::presentation_defaults();SDL_AudioStream* audio_=nullptr;
    std::thread worker_;std::atomic<bool> stopping_=false,done_=false,audioPrimed_=false;std::array<std::atomic<std::uint32_t>,2> inputs_{};
    std::mutex mutex_;std::condition_variable wake_;std::uint64_t published_=0,released_=0;std::string workerError_;
    bool running_=true,sync_=false,block_=false,fpsVisible_=true,audioPaused_=true,screenshot_=false,redraw_=true;
    std::uint64_t consumed_=0,fpsStart_=0,fpsFrames_=0,packets_=0;double fps_=0;unsigned player_=0,action_=0;
    alpha::naomi::FramePacing pacing_;
    std::uint64_t gpuNs_=0,gpuMaxNs_=0,gpuSamples_=0,presentNs_=0,presentMaxNs_=0,uploadBytes_=0,uploadRanges_=0;
    std::uint64_t uploadNs_=0,feedbackNs_=0,displayNs_=0,geometryNs_=0,resourceNs_=0;
    std::atomic<std::uint64_t> gamePhaseNs_=0,renderWaitNs_=0,gamePhaseSamples_=0;
    std::vector<Event> script_;std::size_t event_=0;
    std::mutex vmuMutex_;std::array<fs::path,2> vmuCards_{};unsigned vmuPlayer_=0;
    void rememberVmu(unsigned player,const fs::path& path){std::string error;if(!atomic_write(saveDirectory_/("vmu-player"+std::to_string(player+1)+".txt"),utf8(path),error))throw std::runtime_error(error);std::lock_guard lock(vmuMutex_);vmuCards_[player]=path;}
    struct VmuChoice{std::atomic<bool> done=false;std::string path,error;};
    static void SDLCALL vmuChosen(void* opaque,const char*const* files,int){auto& choice=*static_cast<VmuChoice*>(opaque);if(!files)choice.error=SDL_GetError();else if(files[0])choice.path=files[0];choice.done.store(true,std::memory_order_release);}
    fs::path chooseVmu(bool exporting){
        VmuChoice choice;static constexpr SDL_DialogFileFilter filters[]{{"VMU images and saves","bin;vmu;vms;vmi;dci"},{"All files","*"}};
        auto initial=utf8(exporting?saveDirectory_/("Player"+std::to_string(vmuPlayer_+1)+".vmu"):saveDirectory_);
        static constexpr SDL_DialogFileFilter cardFilter[]{{"VMU card image","bin;vmu"}};
        if(exporting)SDL_ShowSaveFileDialog(vmuChosen,&choice,window_,cardFilter,1,initial.c_str());else SDL_ShowOpenFileDialog(vmuChosen,&choice,window_,filters,2,initial.c_str(),false);
        while(!choice.done.load(std::memory_order_acquire)){SDL_PumpEvents();SDL_Delay(8);}if(!choice.error.empty())throw std::runtime_error(choice.error);return fs::u8path(choice.path);
    }
    void insertVmu(){
        auto source=chooseVmu(false);if(source.empty())return;fs::path current;{std::lock_guard lock(vmuMutex_);current=vmuCards_[vmuPlayer_];}
        auto image=alpha::naomi::vmu::prepare_naomi_card(alpha::naomi::vmu::import_save(source,current.empty()?alpha::naomi::vmu::blank():alpha::naomi::vmu::read(current)),language_);
        auto target=saveDirectory_/"vmu"/("Player"+std::to_string(vmuPlayer_+1)+"-"+std::to_string(SDL_GetTicksNS())+".bin");alpha::naomi::vmu::write(target,image);rememberVmu(vmuPlayer_,target);menu_.notice("VMU READY — RESUME TO INSERT");
    }
    void exportVmu(){fs::path current;{std::lock_guard lock(vmuMutex_);current=vmuCards_[vmuPlayer_];}if(current.empty())throw std::runtime_error("Insert a VMU first");auto target=chooseVmu(true);if(!target.empty()){auto ext=target.extension().string();std::transform(ext.begin(),ext.end(),ext.begin(),[](unsigned char c){return std::tolower(c);});if(ext!=".bin"&&ext!=".vmu")target+=".vmu";alpha::naomi::vmu::write(target,alpha::naomi::vmu::read(current));menu_.notice("VMU EXPORTED");}}
    Row action(std::string id,std::string label,std::function<void()> fn){Row r;r.id=std::move(id);r.label=std::move(label);r.activate=[this,fn]{try{fn();}catch(const std::exception& e){menu_.notice(e.what());}};return r;}
    Row choice(std::string id,std::string label,std::function<std::string()> value,std::function<void(int)> fn){auto r=action(std::move(id),std::move(label),[fn]{fn(1);});r.kind=Kind::Choice;r.value=std::move(value);r.adjust=[this,fn](int d){try{fn(d);}catch(const std::exception& e){menu_.notice(e.what());}};return r;}
    void save(){std::string error;if(!atomic_write(preferences_/"naomi-settings.ini",alpha::naomi::encode_presentation(settings_),error))throw std::runtime_error(error);}
    void gain(){if(audio_&&!SDL_SetAudioStreamGain(audio_,settings_.muted?0.f:float(settings_.volume)/100.f))throw std::runtime_error(SDL_GetError());}
    void configurePacing(){
        double refresh=0;const auto* mode=SDL_GetCurrentDisplayMode(SDL_GetDisplayForWindow(window_));
        if(mode)refresh=mode->refresh_rate_denominator>0&&mode->refresh_rate_numerator>0?double(mode->refresh_rate_numerator)/mode->refresh_rate_denominator:mode->refresh_rate;
        const unsigned matched=alpha::naomi::sixtyHzVsyncInterval(refresh);
        unsigned interval=settings_.vsync?(matched?matched:1):0;sync_=SDL_SetRenderVSync(renderer_,int(interval));
        if(!sync_&&interval>1){interval=1;sync_=SDL_SetRenderVSync(renderer_,1);}
        pacing_.configure(sync_&&settings_.vsync&&matched&&interval==matched,SDL_GetTicksNS());fpsStart_=fpsFrames_=0;fps_=0;
        gpu_.configureFrameQueue(alpha::naomi::presentationQueueFrames(pacing_.displayClock(),sync_&&settings_.vsync));
        std::fprintf(stderr,"NAOMI_PACING clock=%s target_hz=60.000000 display_hz=%.6f vsync_interval=%u vsync_applied=%d catch_up_burst=false\n",pacing_.displayClock()?"display-60":"monotonic-60",refresh,interval,int(sync_));
    }
    alpha::shell::FullscreenShortcut fullscreenShortcut_;
    void fullscreen(){settings_.fullscreen=!settings_.fullscreen;if(!SDL_SetWindowFullscreen(window_,settings_.fullscreen))throw std::runtime_error(SDL_GetError());save();}
    alpha::DisplayPrefs display_;
    Page page(std::string_view id){
        if(id=="filters")return display_.page(menu_,[this]{settings_.integerPixels=false;save();},false);
        Page p;
        if(id==alpha::exitGamePageId)return alpha::exitGamePage(menu_,[this]{running_=false;});
        if(id=="root"||id=="pause") {p.title="STREET FIGHTER ZERO 3 UPPER";p.root=true;p.rows={action("resume","RESUME",[this]{menu_.close();}),action("video","VIDEO OPTIONS",[this]{menu_.navigate("video");}),action("audio","AUDIO OPTIONS",[this]{menu_.navigate("audio");}),action("controls","CONTROLS",[this]{menu_.navigate("controls");}),action("vmu","DIGITAL VMU",[this]{menu_.navigate("vmu");}),action("exit","RETURN TO GAME SELECT",[this]{alpha::requestGameExit(menu_);})};}
        else if(id=="vmu")return alpha::naomi::vmu_page({[this]{return std::to_string(vmuPlayer_+1);},[this]{std::lock_guard lock(vmuMutex_);return vmuCards_[vmuPlayer_].empty()?"EMPTY":"INSERTED";},[this](int){vmuPlayer_^=1;},action("vmu-insert","",[this]{insertVmu();}).activate,action("vmu-export","",[this]{exportVmu();}).activate,action("vmu-eject","",[this]{rememberVmu(vmuPlayer_,{});menu_.notice("VMU EJECTED");}).activate});
        else if(id=="video") {p.title="VIDEO OPTIONS";p.description="NAOMI / DIRECT3D11 / 60 HZ";
            p.rows.push_back(choice("render-mode","RENDER MODE",[this]{return alpha::naomi::renderModeLabel(settings_.renderMode);},[this](int){settings_.renderMode=settings_.renderMode==alpha::naomi::RenderMode::Original?alpha::naomi::RenderMode::Full224:alpha::naomi::RenderMode::Original;gpu_.setRenderMode(settings_.renderMode);save();redraw_=true;}));
            p.rows.push_back(alpha::DisplayPrefs::link(menu_));
            p.rows.push_back(choice("integer","INTEGER PIXELS",[this]{return settings_.renderMode==alpha::naomi::RenderMode::Full224?"4:3 FULL":settings_.integerPixels?"ON":"OFF";},[this](int){if(settings_.renderMode==alpha::naomi::RenderMode::Original){display_.clearFill();settings_.integerPixels=!settings_.integerPixels;save();}}));
            p.rows.push_back(art_.option(menu_));alpha::DisplayPrefs::guard(p.rows.back(),!display_.fill);
            p.rows.push_back(choice("fullscreen","FULLSCREEN",[this]{return settings_.fullscreen?"ON":"OFF";},[this](int){fullscreen();}));
            p.rows.push_back(choice("vsync","VSYNC",[this]{return sync_?(settings_.vsync?"ON":"OFF"):"UNAVAILABLE";},[this](int){settings_.vsync=!settings_.vsync;configurePacing();save();}));
            p.rows.push_back(choice("fps","FPS COUNTER / F10",[this]{return fpsVisible_?"ON":"OFF";},[this](int){fpsVisible_=!fpsVisible_;}));
        }else if(id=="audio") {p.title="AUDIO OPTIONS";p.description="NATIVE GAME AUDIO / STEREO";
            p.rows.push_back(choice("volume","MASTER VOLUME",[this]{return std::to_string(settings_.volume)+"%";},[this](int d){settings_.volume=unsigned(std::clamp(int(settings_.volume)+(d<0?-5:5),0,100));gain();save();}));
            p.rows.push_back(choice("mute","MUTE AUDIO",[this]{return settings_.muted?"ON":"OFF";},[this](int){settings_.muted=!settings_.muted;gain();save();}));
        }else if(id=="controls") {p.title="CONTROLS";p.rows.push_back(choice("player","PLAYER",[this]{return std::to_string(player_+1);},[this](int){player_^=1;}));
            for(unsigned i=0;i<12;++i){auto r=action("bind"+std::to_string(i),input_.action(i).name,[this,i]{action_=i;menu_.navigate("binding");});r.value=[this,i]{return std::string(SDL_GetScancodeName(input_.key(player_,i)))+" / "+input_.label(input_.binding(player_,i));};p.rows.push_back(std::move(r));}
            p.rows.push_back(action("defaults","RESTORE DEFAULT CONTROLS",[this]{input_.reset();std::string error;if(!input_.save(preferences_/"controllers.ini",error))throw std::runtime_error(error);}));
        }else if(id=="binding") {p.title="BIND CONTROL";p.rows={action("keyboard","KEYBOARD",[this]{input_.capture(Capture::Keyboard,player_,action_);menu_.notice("PRESS A KEY / ESC TO CANCEL");}),action("pad","GAMEPAD",[this]{input_.capture(Capture::Gamepad,player_,action_);menu_.notice("PRESS A GAMEPAD CONTROL / ESC TO CANCEL");})};}
        else throw std::runtime_error("Unknown NAOMI menu page");return p;
    }
    void events(double dt){bool wasOpen=menu_.is_open(),wasActive=menu_.active();SDL_Event e;
        while(SDL_PollEvent(&e)) {
            if(fullscreenShortcut_.handle(e,[&]{fullscreen();}))continue;
            if(e.type==SDL_EVENT_QUIT){alpha::requestGameExit(menu_);continue;}
            if(e.type==SDL_EVENT_WINDOW_DISPLAY_CHANGED||e.type==SDL_EVENT_DISPLAY_CURRENT_MODE_CHANGED){configurePacing();redraw_=true;}
            if(e.type==SDL_EVENT_WINDOW_EXPOSED||e.type==SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED)redraw_=true;
            if(e.type==SDL_EVENT_WINDOW_FOCUS_LOST){if(!menu_.is_open())menu_.open(false,"pause");continue;}
            auto mapped=input_.event(e);if(mapped==rhk::ui::InputEvent::Changed){std::string error;menu_.notice(input_.save(preferences_/"controllers.ini",error)?"BINDING SAVED":error);continue;}if(mapped==rhk::ui::InputEvent::Capturing||mapped==rhk::ui::InputEvent::Cancelled)continue;
            if(e.type==SDL_EVENT_KEY_DOWN&&!e.key.repeat){if(e.key.scancode==SDL_SCANCODE_F11){fullscreen();continue;}if(e.key.scancode==SDL_SCANCODE_F10){fpsVisible_=!fpsVisible_;continue;}if(e.key.scancode==SDL_SCANCODE_F12){screenshot_=true;continue;}if(e.key.scancode==SDL_SCANCODE_ESCAPE&&!menu_.is_open()){menu_.open(false,"pause");continue;}}
            overlay_.event(e,menu_);
        }
        overlay_.update(dt,menu_);if(wasActive!=menu_.active())redraw_=true;if(wasOpen&&!menu_.is_open())block_=true;
        auto p1=input_.sample(0),p2=input_.sample(1);if(block_){if(!(p1|p2))block_=false;p1=p2=0;}
        if(script_.empty()){inputs_[0]=menu_.is_open()?0:controls(p1);inputs_[1]=menu_.is_open()?0:controls(p2);}
        const bool pauseAudio=menu_.is_open()||!audioPrimed_;if(audio_&&audioPaused_!=pauseAudio){if(!(pauseAudio?SDL_PauseAudioStreamDevice(audio_):SDL_ResumeAudioStreamDevice(audio_)))throw std::runtime_error(SDL_GetError());audioPaused_=pauseAudio;}
    }
    void drain(){while(auto request=graphics_.take()){try{auto start=SDL_GetTicksNS();auto feedback=gpu_.submit(request->packet);auto elapsed=SDL_GetTicksNS()-start;gpuNs_+=elapsed;gpuMaxNs_=std::max(gpuMaxNs_,elapsed);++gpuSamples_;auto upload=gpu_.lastVideoUpload();uploadBytes_+=upload.bytes;uploadRanges_+=upload.ranges;auto timings=gpu_.lastTimings();uploadNs_+=timings.upload_ns;feedbackNs_+=timings.feedback_ns;displayNs_+=timings.display_ns;geometryNs_+=request->packet.geometry_prepare_ns;resourceNs_+=request->packet.resource_prepare_ns;request->result.set_value(std::move(feedback));++packets_;}catch(...){request->result.set_exception(std::current_exception());throw;}}}
    void draw(){int w,h;if(!SDL_GetRenderOutputSize(renderer_,&w,&h))throw std::runtime_error(SDL_GetError());auto v=alpha::VideoViewport(w,h,640,480,settings_.integerPixels&&settings_.renderMode==alpha::naomi::RenderMode::Original?alpha::DisplayMode::IntegerPixels:alpha::DisplayMode::Authentic);SDL_SetRenderDrawColor(renderer_,0,0,0,255);SDL_RenderClear(renderer_);
        v=display_.view(v,w,h,false);
        const unsigned flags=display_.flags;
        gpu_.draw({float(v.x),float(v.y),float(v.width),float(v.height)},flags);
        if(!display_.fill)art_.draw(renderer_,w,h,v,menu_);
        if(menu_.active())overlay_.draw(menu_);if(fpsVisible_&&!menu_.active())overlay_.canvas([this](auto& painter){char label[48];std::snprintf(label,sizeof(label),"%.2f FPS",fps_);painter.rect(1740,16,160,40,0x10141cce);painter.text(label,1754,20,0xffffffff,true);});
    }
    void screenshot(const fs::path& path){auto* surface=SDL_RenderReadPixels(renderer_,nullptr);if(!surface)throw std::runtime_error(SDL_GetError());fs::create_directories(path.parent_path());bool ok=SDL_SaveBMP(surface,utf8(path).c_str());SDL_DestroySurface(surface);if(!ok)throw std::runtime_error(SDL_GetError());}
public:
    Desktop(SDL_Window* w,SDL_Renderer* r,const fs::path& preferences,alpha::GameLanguage language,bool initial):window_(w),renderer_(r),gpu_(r),brand_(r),art_(preferences,initial),overlay_(r),preferences_(preferences),saveDirectory_(alpha::languageSaveDirectory(preferences,"naomi",language)),language_(language){
        alpha::naomi::vmu::migrate_japanese_storage(preferences,"naomi","naomi-upper.save");fs::create_directories(saveDirectory_);
        fs::create_directories(preferences_);overlay_.set_brand(brand_.texture());std::string error;input_.load(preferences_/"controllers.ini",error);
        for(unsigned p=0;p<2;++p){std::ifstream f(saveDirectory_/("vmu-player"+std::to_string(p+1)+".txt"),std::ios::binary|std::ios::ate);if(f&&f.tellg()>0&&f.tellg()<=32768){std::string text(std::size_t(f.tellg()),'\0');f.seekg(0);f.read(text.data(),text.size());if(f){auto card=fs::u8path(text);std::error_code e;if(fs::is_regular_file(card,e)&&fs::file_size(card,e)==alpha::naomi::vmu::imageSize)vmuCards_[p]=card;}}}
        std::ifstream f(preferences_/"naomi-settings.ini",std::ios::binary|std::ios::ate);if(f){if(f.tellg()<0||f.tellg()>4096)throw std::runtime_error("Invalid NAOMI preferences");std::string text(std::size_t(f.tellg()),'\0');f.seekg(0);f.read(text.data(),text.size());settings_=alpha::naomi::decode_presentation(text);}
        display_.load(preferences_,"naomi",settings_.filter);
        gpu_.setRenderMode(settings_.renderMode);gpu_.setIncrementalVideoUploads(true);
        if(!SDL_SetWindowSize(window_,settings_.windowWidth,settings_.windowHeight))throw std::runtime_error(SDL_GetError());if(settings_.fullscreen&&!SDL_SetWindowFullscreen(window_,true))throw std::runtime_error(SDL_GetError());configurePacing();
        SDL_AudioSpec spec{SDL_AUDIO_S16,2,44100};audio_=SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK,&spec,nullptr,nullptr);if(!audio_)throw std::runtime_error(SDL_GetError());gain();graphics_.on_ready=[this]{wake_.notify_all();};
    }
    ~Desktop(){stopping_=true;graphics_.stop();wake_.notify_all();if(worker_.joinable())worker_.join();if(audio_)SDL_DestroyAudioStream(audio_);}
    void start(const fs::path& game,const fs::path& script,alpha::GameLanguage language){auto image=alpha::naomi::load_game(game);
        if(!script.empty()){std::ifstream f(script);std::string line;while(std::getline(f,line)){if(auto p=line.find('#');p!=std::string::npos)line.resize(p);std::istringstream fields(line);fields>>std::ws;if(fields.eof())continue;Event e{};if(!(fields>>e.frame>>std::hex>>e.players[0]>>e.players[1])||(!script_.empty()&&e.frame<=script_.back().frame)||script_.size()>10000)throw std::runtime_error("Invalid NAOMI controller script");script_.push_back(e);}}
        worker_=std::thread([this,image=std::move(image),language]{try{
            alpha::naomi::HostCallbacks host;auto phaseStart=SDL_GetTicksNS();std::uint64_t phaseRenderWait=0;
            host.language=language;
            host.vmu_cards=[this]{std::lock_guard lock(vmuMutex_);return vmuCards_;};
            host.render=[this,&phaseRenderWait](auto packet){auto start=SDL_GetTicksNS();auto result=graphics_.submit(std::move(packet));phaseRenderWait+=SDL_GetTicksNS()-start;return result;};host.stopping=[this]{return stopping_.load();};
            host.input=[this](unsigned p){return inputs_[p].load();};
            host.audio=[this](auto samples){if(!SDL_PutAudioStreamData(audio_,samples.data(),int(samples.size_bytes())))throw std::runtime_error(SDL_GetError());if(!audioPrimed_&&SDL_GetAudioStreamQueued(audio_)>=8820)audioPrimed_=true;};
            host.vblank=[this,&phaseStart,&phaseRenderWait](auto frame){auto elapsed=SDL_GetTicksNS()-phaseStart;gamePhaseNs_.fetch_add(elapsed>=phaseRenderWait?elapsed-phaseRenderWait:0,std::memory_order_relaxed);renderWaitNs_.fetch_add(phaseRenderWait,std::memory_order_relaxed);gamePhaseSamples_.fetch_add(1,std::memory_order_relaxed);while(event_<script_.size()&&script_[event_].frame<=frame){for(unsigned p=0;p<2;++p)inputs_[p]=script_[event_].players[p];++event_;}std::unique_lock lock(mutex_);++published_;wake_.notify_all();wake_.wait(lock,[&]{return stopping_||released_>=published_;});phaseStart=SDL_GetTicksNS();phaseRenderWait=0;};
            alpha::naomi::run_game(image,saveDirectory_/"naomi-upper.save",host);
        }catch(const std::exception& e){if(!stopping_){std::lock_guard lock(mutex_);workerError_=e.what();}}done_=true;});
    }
    void run(std::uint64_t stopFrames,const fs::path& capture){auto previous=SDL_GetTicksNS();pacing_.reset(previous);std::uint64_t presented=0;
        while(running_){auto now=SDL_GetTicksNS();events(std::min(double(now-previous)/1e9,.1));previous=now;drain();now=SDL_GetTicksNS();
            std::uint64_t pending;{std::lock_guard lock(mutex_);pending=published_;if(!workerError_.empty())throw std::runtime_error(workerError_);}
            if(done_&&!stopping_)throw std::runtime_error("NAOMI game stopped before returning to game select");
            if(menu_.is_open()){pacing_.reset(now);fpsStart_=fpsFrames_=0;fps_=0;gpuNs_=gpuMaxNs_=gpuSamples_=presentNs_=presentMaxNs_=uploadBytes_=uploadRanges_=0;uploadNs_=feedbackNs_=displayNs_=geometryNs_=resourceNs_=0;gamePhaseNs_=0;renderWaitNs_=0;gamePhaseSamples_=0;}
            bool fresh=!menu_.is_open()&&pending>consumed_&&pacing_.ready(now);
            if(fresh){consumed_=pending;pacing_.released(now);}
            // The completed field is immutable. Let the ordered game worker
            // prepare its next field while this one is presented / waiting on
            // VSync. GPU requests still execute only on this window thread.
            if(fresh){{std::lock_guard lock(mutex_);released_=consumed_;}wake_.notify_all();}
            // Re-presenting an unchanged game frame can consume the VBlank
            // that the next real frame needs, turning a near-budget workload
            // into half-refresh playback. Redraw idle frames only for UI work.
            if(fresh||redraw_||screenshot_||(menu_.active()&&now-presented>=16666666)){draw();redraw_=false;if(screenshot_){screenshot(alpha::crash::currentPath.parent_path()/("NAOMI_Frame_"+std::to_string(consumed_)+".bmp"));screenshot_=false;}auto start=SDL_GetTicksNS();if(!SDL_RenderPresent(renderer_))throw std::runtime_error(SDL_GetError());presented=SDL_GetTicksNS();auto elapsed=presented-start;if(fresh){presentNs_+=elapsed;presentMaxNs_=std::max(presentMaxNs_,elapsed);}}
            if(fresh){auto completed=SDL_GetTicksNS();if(!fpsStart_)fpsStart_=completed;else if(++fpsFrames_&&completed-fpsStart_>=1000000000){fps_=double(fpsFrames_)*1e9/double(completed-fpsStart_);auto phaseSamples=gamePhaseSamples_.exchange(0);auto gameNs=gamePhaseNs_.exchange(0),waitNs=renderWaitNs_.exchange(0);auto avg=[&](std::uint64_t ns){return gpuSamples_?double(ns)/double(gpuSamples_)/1e6:0.;};std::fprintf(stderr,"NAOMI_PHASES game_ms_avg=%.3f render_wait_ms_avg=%.3f geometry_prepare_ms_avg=%.3f resource_prepare_ms_avg=%.3f upload_submit_ms_avg=%.3f feedback_wait_ms_avg=%.3f display_submit_ms_avg=%.3f borrowed_vram=true\n",phaseSamples?double(gameNs)/double(phaseSamples)/1e6:0.,phaseSamples?double(waitNs)/double(phaseSamples)/1e6:0.,avg(geometryNs_),avg(resourceNs_),avg(uploadNs_),avg(feedbackNs_),avg(displayNs_));uploadNs_=feedbackNs_=displayNs_=geometryNs_=resourceNs_=0;std::fprintf(stderr,"NAOMI_PERF fps=%.3f frames=%llu packets=%llu audio_queued_bytes=%d target_hz=60.000000 pacing=%s missed_host_slots=%llu gpu_ms_avg=%.3f gpu_ms_max=%.3f present_ms_avg=%.3f present_ms_max=%.3f upload_mib_avg=%.3f upload_ranges_avg=%.2f\n",fps_,(unsigned long long)consumed_,(unsigned long long)packets_,SDL_GetAudioStreamQueued(audio_),pacing_.displayClock()?"display-60":"monotonic-60",(unsigned long long)pacing_.missedSlots(),gpuSamples_?double(gpuNs_)/double(gpuSamples_)/1e6:0.,double(gpuMaxNs_)/1e6,double(presentNs_)/double(fpsFrames_)/1e6,double(presentMaxNs_)/1e6,gpuSamples_?double(uploadBytes_)/double(gpuSamples_)/1048576.:0.,gpuSamples_?double(uploadRanges_)/double(gpuSamples_):0.);fpsStart_=completed;fpsFrames_=0;gpuNs_=gpuMaxNs_=gpuSamples_=presentNs_=presentMaxNs_=uploadBytes_=uploadRanges_=0;}}
            if(stopFrames&&consumed_>=stopFrames)break;
            // Wake immediately for native GPU requests / completed fields.
            // A fixed 1 ms sleep was eating the remaining frame-budget margin.
            const auto clock=SDL_GetTicksNS(),due=pacing_.deadline();
            if(!menu_.is_open()&&pending>consumed_&&!pacing_.displayClock()&&due>clock){SDL_DelayPrecise(due-clock);continue;}
            const auto delay=due>clock?std::min<std::uint64_t>(1000000,due-clock):1000000;
            std::unique_lock lock(mutex_);wake_.wait_for(lock,std::chrono::nanoseconds(delay),[&]{return stopping_||graphics_.pending()||(!menu_.is_open()&&published_>consumed_&&pacing_.ready(SDL_GetTicksNS()));});
        }
        if(!capture.empty()){draw();screenshot(capture);}stopping_=true;wake_.notify_all();
    }
};
}
int main(int argc,char** argv)try{
    alpha::crash::initialize(argc?argv[0]:"AlphaNaomi","AlphaNaomi");alpha::crash::select("naomi","native startup");fs::path game,preferences,capture,script;std::uint64_t frames=0;bool initial=true;auto language=alpha::GameLanguage::English;
    for(int i=1;i<argc;++i){std::string a=argv[i];if(a=="--game"&&i+1<argc)game=fs::u8path(argv[++i]);else if(a=="--bezel-default"&&i+1<argc){std::string value=argv[++i];if(value!="on"&&value!="off")throw std::runtime_error("Invalid bezel default");initial=value=="on";}else if(a=="--language"&&i+1<argc)language=alpha::parseGameLanguage(argv[++i]);else if(a=="--preferences"&&i+1<argc)preferences=fs::u8path(argv[++i]);else if(a=="--frames"&&i+1<argc)frames=std::stoull(argv[++i]);else if(a=="--capture"&&i+1<argc)capture=fs::u8path(argv[++i]);else if(a=="--script"&&i+1<argc)script=fs::u8path(argv[++i]);else throw std::runtime_error("Invalid NAOMI command-line option");}
    if(game.empty())throw std::runtime_error("Select the NAOMI disc from Alpha Anthology");SDL_SetMainReady();if(sodium_init()<0||!SDL_Init(SDL_INIT_VIDEO|SDL_INIT_AUDIO|SDL_INIT_GAMEPAD))throw std::runtime_error(SDL_GetError());
    if(preferences.empty()){char* path=SDL_GetPrefPath("NativeRecomp","AlphaAnthology");if(!path)throw std::runtime_error(SDL_GetError());preferences=fs::u8path(path);SDL_free(path);}
    alpha::gpu::coreRole(0,"NAOMI window and GPU submission");auto* window=SDL_CreateWindow(alpha::shell::title,1920,1080,SDL_WINDOW_RESIZABLE);if(!window)throw std::runtime_error(SDL_GetError());SDL_SetWindowMinimumSize(window,640,360);auto* renderer=SDL_CreateRenderer(window,"direct3d11");if(!renderer)throw std::runtime_error(SDL_GetError());
    {Desktop app(window,renderer,preferences,language,initial);alpha::LanguageSaveNotice notice(renderer,language,"STREET FIGHTER ZERO 3 UPPER / NAOMI");if(notice.run()){app.start(fs::absolute(game),script,language);app.run(frames,capture);}}SDL_DestroyRenderer(renderer);SDL_DestroyWindow(window);SDL_Quit();alpha::crash::finish();return 0;
}catch(const std::exception& e){alpha::crash::report(e.what());std::fprintf(stderr,"NAOMI_NATIVE_ERROR %s\n",e.what());SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR,"Alpha Anthology / NAOMI",e.what(),nullptr);return 2;}
