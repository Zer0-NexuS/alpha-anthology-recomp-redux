// Native Windows PUBLICITY host. The private capture target uses the same GPU renderer.
#define SDL_MAIN_HANDLED
#include "publicity/game_data.h"
#include "control_catalog.h"
#include "publicity/build_version.h"
#include "publicity/pause_menu.h"
#include "publicity/presentation.h"
#include "publicity/widescreen.h"
#include "../third_party/publicity-cps2recomp/machine/machine.h"
#include "../third_party/publicity-cps2recomp/port/gpu_picture.h"
#include <SDL3/SDL_main.h>
#include <fstream>
#include <sstream>
#include <set>
#include <cmath>
#include <cstdio>
#ifndef _WIN32
#include "../third_party/publicity-cps2recomp/runtime/state.h"
#include "../tests/publicity_graphics_record.h"
#endif

namespace fs=std::filesystem;
static fs::path path(std::string_view s){return fs::path(std::u8string(reinterpret_cast<const char8_t*>(s.data()),s.size()));}
static std::string utf8(const fs::path& p){auto s=p.u8string();return{reinterpret_cast<const char*>(s.data()),s.size()};}
static void capture(SDL_GPUDevice* device,SDL_GPUTexture* texture,unsigned w,unsigned h,const fs::path& file){
    SDL_GPUTransferBufferCreateInfo info{};info.usage=SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD;info.size=w*h*4;
    auto* transfer=SDL_CreateGPUTransferBuffer(device,&info);if(!transfer)throw std::runtime_error(SDL_GetError());
    auto* commands=SDL_AcquireGPUCommandBuffer(device);auto* copy=SDL_BeginGPUCopyPass(commands);
    SDL_GPUTextureRegion region{};region.texture=texture;region.w=w;region.h=h;region.d=1;
    SDL_GPUTextureTransferInfo to{};to.transfer_buffer=transfer;to.pixels_per_row=w;to.rows_per_layer=h;
    SDL_DownloadFromGPUTexture(copy,&region,&to);SDL_EndGPUCopyPass(copy);
    auto* fence=SDL_SubmitGPUCommandBufferAndAcquireFence(commands);if(!fence||!SDL_WaitForGPUFences(device,true,&fence,1))throw std::runtime_error(SDL_GetError());
    auto* pixels=SDL_MapGPUTransferBuffer(device,transfer,false);if(!pixels)throw std::runtime_error(SDL_GetError());
    size_t bytes=0;void* png=tdefl_write_image_to_png_file_in_memory(pixels,w,h,4,&bytes);
    if(!png)throw std::runtime_error("PUBLICITY screenshot encoding failed");
    fs::create_directories(file.parent_path());std::ofstream out(file,std::ios::binary);out.write(static_cast<const char*>(png),bytes);mz_free(png);
    SDL_UnmapGPUTransferBuffer(device,transfer);SDL_ReleaseGPUFence(device,fence);SDL_ReleaseGPUTransferBuffer(device,transfer);
    if(!out)throw std::runtime_error("PUBLICITY screenshot write failed");
}
int main(int argc,char**argv){try{
    fs::path game,prefs=fs::current_path()/"preferences",captures;bool japan=false,headless=false,script=false,captureNative=false;unsigned frames=0;std::string aspectOverride,filterOverride;
#ifndef _WIN32
    int reviewStage=-1,reviewGauge=-1;bool reviewTwoPlayer=false,reviewCorners=false;fs::path reviewTrace,reviewRecords;
    std::set<unsigned> reviewCaptureFields;
#endif
    for(int i=1;i<argc;++i){std::string_view a=argv[i];if(a=="--game"&&i+1<argc)game=path(argv[++i]);else if(a=="--preferences"&&i+1<argc)prefs=path(argv[++i]);else if(a=="--region"&&i+1<argc){auto region=std::string_view(argv[++i]);if(region!="usa"&&region!="japan")throw std::runtime_error("Invalid PUBLICITY region");japan=region=="japan";}else if(a=="--frames"&&i+1<argc)frames=std::stoul(argv[++i]);else if(a=="--capture-dir"&&i+1<argc)captures=path(argv[++i]);else if(a=="--script")script=true;else if(a=="--capture-native")captureNative=true;else if(a=="--aspect"&&i+1<argc)aspectOverride=argv[++i];else if(a=="--filter"&&i+1<argc)filterOverride=argv[++i];
#ifndef _WIN32
        else if(a=="--headless")headless=true;
        else if(a=="--review-stage"&&i+1<argc){reviewStage=std::stoi(argv[++i]);if(reviewStage<0||reviewStage>12)throw std::runtime_error("Invalid review stage");}
        else if(a=="--review-two-player")reviewTwoPlayer=true;
        else if(a=="--review-corners")reviewCorners=true;
        else if(a=="--review-trace"&&i+1<argc)reviewTrace=path(argv[++i]);
        else if(a=="--review-records"&&i+1<argc)reviewRecords=path(argv[++i]);
        else if(a=="--review-capture-field"&&i+1<argc)reviewCaptureFields.insert(std::stoul(argv[++i]));
        else if(a=="--review-gauge"&&i+1<argc){reviewGauge=std::stoi(argv[++i]);if(reviewGauge<0||reviewGauge>0x90)throw std::runtime_error("Invalid review gauge");}
#endif
        else throw std::runtime_error("Invalid PUBLICITY launch option");}
    fs::create_directories(prefs);fs::path logs=fs::path(SDL_GetBasePath())/"logs";fs::create_directories(logs);std::ofstream log(logs/"AlphaPublicity.log",std::ios::trunc);
    alpha::PresentationOptions settings;
    if(fs::exists(prefs/"publicity-settings.ini")){std::ifstream f(prefs/"publicity-settings.ini",std::ios::binary);std::string text((std::istreambuf_iterator<char>(f)),{});settings=alpha::PresentationOptions::decode(text);}
    if(!aspectOverride.empty()){if(aspectOverride!="4:3"&&aspectOverride!="16:9")throw std::runtime_error("Invalid PUBLICITY aspect");settings.original=aspectOverride=="4:3";if(!settings.original)settings.integerPixels=false;}
    if(!filterOverride.empty()){const std::array<const char*,5> names{"nearest","normal2x","bilinear","sharp","crt"};auto it=std::find(names.begin(),names.end(),filterOverride);if(it==names.end())throw std::runtime_error("Invalid PUBLICITY filter");settings.filter=alpha::VideoFilter(it-names.begin());}
    auto rom=alpha::publicity::load(game,japan);cps2recomp::Machine board(rom);board.cpuMode=cps2recomp::M68K::Mode::Native;board.soundMode=cps2recomp::Z80::Mode::Native;board.ownPicture=false;board.Reset();board.nativeVideo.recording=true;
    if(headless)SDL_SetHint(SDL_HINT_VIDEO_DRIVER,"offscreen");
    if(!SDL_Init(SDL_INIT_VIDEO|SDL_INIT_GAMEPAD|(headless?0:SDL_INIT_AUDIO)))throw std::runtime_error(SDL_GetError());
    SDL_Window* window=nullptr;
    if(!headless){window=SDL_CreateWindow(japan?"Street Fighter Zero (Japan / Capcom Power System Changer) — " ALPHA_PUBLICITY_LABEL:"Street Fighter Alpha: Warriors' Dreams (Capcom Power System Changer) — " ALPHA_PUBLICITY_LABEL,settings.windowWidth,settings.windowHeight,SDL_WINDOW_RESIZABLE|SDL_WINDOW_HIGH_PIXEL_DENSITY);if(!window)throw std::runtime_error(SDL_GetError());}
    auto* device=SDL_CreateGPUDevice(SDL_GPU_SHADERFORMAT_SPIRV,false,"vulkan");if(!device)throw std::runtime_error(std::string("PUBLICITY requires a hardware Vulkan GPU: ")+SDL_GetError());
    if(window&&(!SDL_ClaimWindowForGPUDevice(device,window)||!SDL_SetGPUSwapchainParameters(device,window,SDL_GPU_SWAPCHAINCOMPOSITION_SDR,settings.vsync?SDL_GPU_PRESENTMODE_VSYNC:SDL_GPU_PRESENTMODE_IMMEDIATE)))throw std::runtime_error(SDL_GetError());
    port::GpuPicture picture;std::string error;if(!picture.Open(device,rom.graphics.data(),rom.graphics.size(),error))throw std::runtime_error(error);
    alpha::publicity::Presentation presentation(device);
    alpha::publicity::Widescreen widescreen;
    std::unique_ptr<alpha::publicity::PauseMenu> pauseMenu;
    if(window)pauseMenu=std::make_unique<alpha::publicity::PauseMenu>(device,fs::path(SDL_GetBasePath())/"data/menu");
    board.nativeVideo.frameUser=&picture;board.nativeVideo.frameDrawn=[](const auto& frame,void* user){auto& p=*static_cast<port::GpuPicture*>(user);if(!port::GpuPicture::Drawable(frame))return;p.Keep(frame);};
    rhk::ui::InputMapper input(alpha::controlActions());input.load(prefs/"controllers.ini",error);
    SDL_AudioSpec spec{SDL_AUDIO_S16,2,cps2recomp::QSound::kSampleRate};auto* audio=headless?nullptr:SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK,&spec,nullptr,nullptr);if(!headless&&!audio)throw std::runtime_error(SDL_GetError());
    if(audio)SDL_ResumeAudioStreamDevice(audio);
    bool running=true,paused=false,shot=false,showFps=false,blockUntilNeutral=true;uint64_t frame=0,epoch=SDL_GetTicksNS(),pausedAt=0;unsigned gpuFrames=0;
    auto saveSettings=[&]{std::string error;if(!rhk::ui::atomic_write(prefs/"publicity-settings.ini",settings.encode(),error))throw std::runtime_error(error);};
    auto applySettings=[&]{
        if(window){if(!SDL_SetWindowFullscreen(window,settings.fullscreen))throw std::runtime_error(SDL_GetError());if(!SDL_SetGPUSwapchainParameters(device,window,SDL_GPU_SWAPCHAINCOMPOSITION_SDR,settings.vsync?SDL_GPU_PRESENTMODE_VSYNC:SDL_GPU_PRESENTMODE_IMMEDIATE))throw std::runtime_error(SDL_GetError());}
        if(audio&&!SDL_SetAudioStreamGain(audio,settings.muted?0.f:float(settings.volume)/100.f))throw std::runtime_error(SDL_GetError());
    };
    applySettings();if(pauseMenu)pauseMenu->configure(settings,&input,prefs,applySettings,&showFps);
    log<<"PUBLICITY " ALPHA_PUBLICITY_LABEL " region="<<(japan?"Japan":"USA")<<" refresh_hz=59.6294 main=native sound=native renderer="<<SDL_GetGPUDeviceDriver(device)<<" cpu_picture=disabled aspect="<<(settings.original?"4:3":"16:9")<<" filter="<<alpha::videoFilterNames[unsigned(settings.filter)]<<" vsync="<<settings.vsync<<"\n";log.flush();
    #ifndef _WIN32
    std::ofstream reviewLog;if(!reviewTrace.empty())reviewLog.open(reviewTrace);
#endif
    constexpr long double rate=59.6294L;std::set<unsigned> captureFrames{1500,2000,2200,2400,3000,4000,5000,6000};
#ifndef _WIN32
    if(!reviewCaptureFields.empty())captureFrames=std::move(reviewCaptureFields);
#endif
    while(running&&(!frames||frame<frames)){
        SDL_Event e;while(SDL_PollEvent(&e)){
            auto mapped=input.event(e);if(mapped==rhk::ui::InputEvent::Changed){if(pauseMenu)pauseMenu->menu.notice(input.save(prefs/"controllers.ini",error)?"BINDING SAVED":error);continue;}if(mapped==rhk::ui::InputEvent::Capturing||mapped==rhk::ui::InputEvent::Cancelled)continue;
            if(e.type==SDL_EVENT_QUIT){if(pauseMenu)alpha::requestGameExit(pauseMenu->menu);else running=false;continue;}
            if(e.type==SDL_EVENT_WINDOW_RESIZED&&window&&!settings.fullscreen){int w=0,h=0;SDL_GetWindowSize(window,&w,&h);settings.windowWidth=std::clamp(w,640,8192);settings.windowHeight=std::clamp(h,360,8192);saveSettings();}
            bool opening=false;
            if(pauseMenu&&!pauseMenu->menu.is_open()&&((e.type==SDL_EVENT_KEY_DOWN&&!e.key.repeat&&(e.key.scancode==SDL_SCANCODE_HOME||e.key.scancode==SDL_SCANCODE_ESCAPE))||(e.type==SDL_EVENT_GAMEPAD_BUTTON_DOWN&&e.gbutton.button==SDL_GAMEPAD_BUTTON_GUIDE))){pauseMenu->menu.open(true);opening=true;}
            if(pauseMenu&&pauseMenu->menu.is_open()&&!opening)pauseMenu->event(e);
            if(e.type==SDL_EVENT_KEY_DOWN&&!e.key.repeat){if(e.key.scancode==SDL_SCANCODE_F10)showFps=!showFps;if(e.key.scancode==SDL_SCANCODE_F12)shot=true;if(e.key.scancode==SDL_SCANCODE_F11&&window){settings.fullscreen=!settings.fullscreen;applySettings();saveSettings();}}
        }
        if(pauseMenu&&pauseMenu->exit)running=false;if(!running)break;
        const bool nowPaused=pauseMenu&&pauseMenu->menu.is_open();
        if(nowPaused!=paused){paused=nowPaused;if(paused){pausedAt=SDL_GetTicksNS();if(audio)SDL_PauseAudioStreamDevice(audio);}else{epoch+=SDL_GetTicksNS()-pausedAt;blockUntilNeutral=true;if(audio)SDL_ResumeAudioStreamDevice(audio);}}
        if(pauseMenu&&pauseMenu->reset){board.Reset();board.ownPicture=false;board.nativeVideo.recording=true;pauseMenu->reset=false;applySettings();if(audio)SDL_ClearAudioStream(audio);}
        if(paused){
            auto* commands=SDL_AcquireGPUCommandBuffer(device);if(!commands)throw std::runtime_error(SDL_GetError());auto* texture=pauseMenu->draw(commands);
            SDL_GPUTexture* swap=nullptr;Uint32 w=0,h=0;if(!SDL_WaitAndAcquireGPUSwapchainTexture(commands,window,&swap,&w,&h))throw std::runtime_error(SDL_GetError());
            if(swap){SDL_GPUBlitInfo blit{};blit.source.texture=texture;blit.source.w=1920;blit.source.h=1080;blit.destination.texture=swap;blit.destination.w=w;blit.destination.h=h;blit.load_op=SDL_GPU_LOADOP_CLEAR;blit.clear_color={0,0,0,1};blit.filter=SDL_GPU_FILTER_LINEAR;SDL_BlitGPUTexture(commands,&blit);}
            if(!SDL_SubmitGPUCommandBuffer(commands))throw std::runtime_error(SDL_GetError());SDL_Delay(8);continue;
        }
        if(!headless){const uint64_t target=epoch+uint64_t((long double)frame*1000000000.L/rate);const uint64_t now=SDL_GetTicksNS();if(target>now){SDL_DelayPrecise(target-now);continue;}}
        board.players[0]=script?0:input.sample(0)&0xfff;board.players[1]=script?0:input.sample(1)&0xfff;
        if(!script&&blockUntilNeutral){if(!(board.players[0]|board.players[1]))blockUntilNeutral=false;board.players[0]=board.players[1]=0;}
        if(script){if(frame>=2100&&frame<2110)board.players[0]=1<<10;if((frame>=2300&&frame<2310)||(frame>=2500&&frame<2510))board.players[0]=1<<4;if(frame>=2800&&frame%60<10)board.players[0]=(1<<4)|(1<<7);}
#ifndef _WIN32
        if(reviewTwoPlayer&&script){if(frame>=2100&&frame<2110)board.players[1]=1<<10;if((frame>=2300&&frame<2310)||(frame>=2500&&frame<2510))board.players[1]=1<<4;}
        // Select before the original stage graphics loader starts. Changing
        // this only after frame 2900 mismatches the stage palette and art.
        if(reviewStage>=0&&frame>=2500&&frame<=2950)board.Write16(0xffae00,reviewStage*2);
        if(reviewCorners&&frame>=3300){unsigned pad=frame<4300?(1u<<1):(1u<<0);board.players[0]=board.players[1]=pad;}
        if(reviewGauge>=0&&frame>=3300){board.Write16(0xff84be,reviewGauge);board.Write16(0xff88be,reviewGauge);}
        const int reviewInputs[]={int16_t(board.Read16(0xff82a0)),board.Read16(0xff82c4),board.Read16(0xff82c6),board.Read16(0xffae00)/2};
#endif
        widescreen.beforeFrame(board,!settings.original);board.RunFrame();++frame;
#ifndef _WIN32
        if(!reviewRecords.empty()&&((frame>=3300&&frame<=5100&&frame%60==0)||captureFrames.contains(unsigned(frame)))){
            cps2recomp::NativeVideo::FrameData data;if(board.nativeVideo.LastFrame(data))alpha::publicity::review::record(reviewRecords/(std::to_string(frame)+".graphics"),data,reviewInputs);
        }
        if(reviewLog){
            std::vector<uint8_t> cpu;cps2recomp::Archive ar(cpu,true);board.cpu.Serialize(ar);board.soundCpu.Serialize(ar);
            uint64_t h=14695981039346656037ull;auto add=[&](const void* ptr,size_t bytes){const auto*p=static_cast<const uint8_t*>(ptr);for(size_t i=0;i<bytes;++i)h=(h^p[i])*1099511628211ull;};
            add(cpu.data(),cpu.size());add(board.ram.data(),board.ram.size());add(board.videoRam.data(),board.videoRam.size());add(board.cpsA,sizeof(board.cpsA));add(board.cpsB,sizeof(board.cpsB));add(board.objectRegs,sizeof(board.objectRegs));add(board.audio.data(),board.audio.size()*sizeof(int16_t));
            reviewLog<<frame<<' '<<std::hex<<h<<std::dec<<' '<<board.Read16(0xff82a0)<<' '<<board.Read16(0xff82c4)<<' '<<board.Read16(0xff82c6)<<' '<<board.Read16(0xffae00)/2<<' '<<board.cpu.interpreted<<' '<<board.soundCpu.interpreted<<'\n';
        }
#endif
        if(settings.mono)for(size_t n=0;n+1<board.audio.size();n+=2){auto sample=int16_t((int(board.audio[n])+int(board.audio[n+1]))/2);board.audio[n]=board.audio[n+1]=sample;}
        if(audio&&!board.audio.empty()){if(!SDL_PutAudioStreamData(audio,board.audio.data(),int(board.audio.size()*2)))throw std::runtime_error(SDL_GetError());}
        board.audio.clear();
        const bool save=shot||(!captures.empty()&&captureFrames.contains(unsigned(frame)));const bool draw=!headless||save;
        if(draw&&picture.CanDrawKept()){
            auto* commands=SDL_AcquireGPUCommandBuffer(device);if(!commands)throw std::runtime_error(SDL_GetError());
            auto* texture=picture.DrawKept(commands,nullptr,false);if(!texture)throw std::runtime_error("PUBLICITY GPU frame is unavailable");++gpuFrames;
            SDL_GPUTexture* swap=nullptr;Uint32 w=settings.windowWidth,h=settings.windowHeight;
            if(window){Uint32 sw=0,sh=0;if(!SDL_WaitAndAcquireGPUSwapchainTexture(commands,window,&swap,&sw,&sh))throw std::runtime_error(SDL_GetError());if(swap){w=sw;h=sh;}}
            auto* shown=presentation.draw(commands,texture,picture.KeptWidth(),224,w,h,settings);
            if(swap){SDL_GPUBlitInfo blit{};blit.source.texture=shown;blit.source.w=w;blit.source.h=h;blit.destination.texture=swap;blit.destination.w=w;blit.destination.h=h;blit.load_op=SDL_GPU_LOADOP_CLEAR;blit.clear_color={0,0,0,1};blit.filter=SDL_GPU_FILTER_NEAREST;SDL_BlitGPUTexture(commands,&blit);}
            if(!SDL_SubmitGPUCommandBuffer(commands))throw std::runtime_error(SDL_GetError());
            if(save){auto folder=captures.empty()?prefs/"screenshots":captures;auto name=(japan?"Japan_":"USA_")+std::to_string(frame)+".png";capture(device,shown,w,h,folder/name);if(captureNative)capture(device,texture,picture.KeptWidth(),224,folder/"native"/name);shot=false;}
        }
        if(window&&frame%60==0){char title[192];const double elapsed=double(SDL_GetTicksNS()-epoch)/1e9;std::snprintf(title,sizeof(title),"%s — " ALPHA_PUBLICITY_LABEL " | %.2f FPS | 59.6294 Hz",japan?"Street Fighter Zero (Japan / Capcom Power System Changer)":"Street Fighter Alpha: Warriors' Dreams (Capcom Power System Changer)",frame/std::max(0.001,elapsed));SDL_SetWindowTitle(window,showFps?title:(japan?"Street Fighter Zero (Japan / Capcom Power System Changer) — " ALPHA_PUBLICITY_LABEL:"Street Fighter Alpha: Warriors' Dreams (Capcom Power System Changer) — " ALPHA_PUBLICITY_LABEL));}
        if(frame%600==0){log<<"frame="<<frame<<" main_interpreted="<<board.cpu.interpreted<<" sound_interpreted="<<board.soundCpu.interpreted<<" gpu_frames="<<gpuFrames<<" region_value="<<board.Read16(0xff8190)<<'\n';log.flush();}
    }
    log<<"PUBLICITY_COMPLETE frames="<<frame<<" main_interpreted="<<board.cpu.interpreted<<" sound_interpreted="<<board.soundCpu.interpreted<<" gpu_frames="<<gpuFrames<<'\n';log.flush();
    if(audio)SDL_DestroyAudioStream(audio);SDL_WaitForGPUIdle(device);pauseMenu.reset();presentation.close();picture.Close();if(window)SDL_ReleaseWindowFromGPUDevice(device,window);SDL_DestroyGPUDevice(device);if(window)SDL_DestroyWindow(window);SDL_Quit();return 0;
}catch(const std::exception& e){
    std::fprintf(stderr,"PUBLICITY_ERROR %s\n",e.what());
    if(auto* base=SDL_GetBasePath()){fs::path folder=fs::path(base)/"logs";std::error_code ec;fs::create_directories(folder,ec);std::ofstream f(folder/"AlphaPublicity.log",std::ios::app);f<<"PUBLICITY_ERROR "<<e.what()<<'\n';}
    SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR,"Alpha Anthology / Capcom Power System Changer",e.what(),nullptr);return 1;
}}
