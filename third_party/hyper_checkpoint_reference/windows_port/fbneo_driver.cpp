// Fresh Anthology-derived native 68000 program on an expanded CPS2-style board.
#include "burnint.h"
#include "m68000_intf.h"
#ifndef LSB_FIRST
#error Hyper desktop FBNeo requires LSB_FIRST for its word-swapped 68000 memory.
#endif
#include <chrono>
extern INT32 nAudSampleRate[8];
extern UINT32 nAudSelect;
static double native_frame_us[4]={};
static double native_us(std::chrono::steady_clock::time_point a,std::chrono::steady_clock::time_point b){return std::chrono::duration<double,std::micro>(b-a).count();}
#define UPPER_FBNEO_DRIVER 1
#include "game_platform.hpp"
#include "native_qsound.hpp"
#include "rom_catalog.hpp"
#ifdef UPPER_ONLY_BUILD
// These front-end/common device references belong to unrelated systems and
// are inert in the single-game Windows package.
bool IsNeoGeoCD(){return false;}
UINT8 PCEDips[4]={};
#endif
extern "C" void upper_trap(uint32_t code){throw std::runtime_error("source_trap_"+std::to_string(code));}
extern "C" void ps2_gif_fifo_write(ps2_gif*,uint128_t,int){throw std::runtime_error("PS2_GIF_output");}
static UINT8 NativeJoy[2][13],NativeReset,NativeRecalc;
static std::unique_ptr<NativeGame> native_game;
static std::unique_ptr<NativeSound> native_sound;
static std::string native_failure;
#include "native_verification.hpp"
// Keep every Upper graphics member resident. Console/menu graphics below X_0351
// previously caused synchronous ZIP reads during gameplay transitions.
static std::map<std::string,std::vector<uint8_t>> native_graphics;
static size_t native_graphics_bytes=0;
static struct BurnInputInfo NativeUpperInputList[]={
 {"P1 Coin",BIT_DIGITAL,NativeJoy[0]+0,"p1 coin"},{"P1 Start",BIT_DIGITAL,NativeJoy[0]+1,"p1 start"},
 {"P1 Up",BIT_DIGITAL,NativeJoy[0]+2,"p1 up"},{"P1 Down",BIT_DIGITAL,NativeJoy[0]+3,"p1 down"},{"P1 Left",BIT_DIGITAL,NativeJoy[0]+4,"p1 left"},{"P1 Right",BIT_DIGITAL,NativeJoy[0]+5,"p1 right"},
 {"P1 Weak Punch",BIT_DIGITAL,NativeJoy[0]+6,"p1 fire 1"},{"P1 Medium Punch",BIT_DIGITAL,NativeJoy[0]+7,"p1 fire 2"},{"P1 Strong Punch",BIT_DIGITAL,NativeJoy[0]+8,"p1 fire 3"},
 {"P1 Weak Kick",BIT_DIGITAL,NativeJoy[0]+9,"p1 fire 4"},{"P1 Medium Kick",BIT_DIGITAL,NativeJoy[0]+10,"p1 fire 5"},{"P1 Strong Kick",BIT_DIGITAL,NativeJoy[0]+11,"p1 fire 6"},
 {"P1 Select",BIT_DIGITAL,NativeJoy[0]+12,"p1 select"},
 {"P2 Coin",BIT_DIGITAL,NativeJoy[1]+0,"p2 coin"},{"P2 Start",BIT_DIGITAL,NativeJoy[1]+1,"p2 start"},
 {"P2 Up",BIT_DIGITAL,NativeJoy[1]+2,"p2 up"},{"P2 Down",BIT_DIGITAL,NativeJoy[1]+3,"p2 down"},{"P2 Left",BIT_DIGITAL,NativeJoy[1]+4,"p2 left"},{"P2 Right",BIT_DIGITAL,NativeJoy[1]+5,"p2 right"},
 {"P2 Weak Punch",BIT_DIGITAL,NativeJoy[1]+6,"p2 fire 1"},{"P2 Medium Punch",BIT_DIGITAL,NativeJoy[1]+7,"p2 fire 2"},{"P2 Strong Punch",BIT_DIGITAL,NativeJoy[1]+8,"p2 fire 3"},
 {"P2 Weak Kick",BIT_DIGITAL,NativeJoy[1]+9,"p2 fire 4"},{"P2 Medium Kick",BIT_DIGITAL,NativeJoy[1]+10,"p2 fire 5"},{"P2 Strong Kick",BIT_DIGITAL,NativeJoy[1]+11,"p2 fire 6"},
 {"P2 Select",BIT_DIGITAL,NativeJoy[1]+12,"p2 select"},{"Reset",BIT_DIGITAL,&NativeReset,"reset"},
};
STDINPUTINFO(NativeUpper)
static std::vector<uint8_t> NativeReadRom(const std::string& name){
 for(auto& f:native_rom_files)if(name==f.name){std::vector<uint8_t> b(f.size);if(BurnLoadRom(b.data(),f.index,1))throw std::runtime_error("ROM_load "+name);return b;}
 throw std::runtime_error("ROM_member_missing "+name);
}
static std::vector<uint8_t> NativeLoad(const std::string& name){auto found=native_graphics.find(name);return found==native_graphics.end()?NativeReadRom(name):found->second;}
static std::shared_ptr<NativeAudioStream> NativeMusicStream(const std::string& name){
 for(auto& f:native_rom_files)if(name==f.name)return NativeOpenAudioStream(f.index);
 throw std::runtime_error("music_member_missing "+name);
}
static void NativePreloadGraphics(){native_graphics.clear();native_graphics_bytes=0;for(auto& f:native_rom_files)if(f.name[0]=='X'&&f.name[1]=='_'){
 unsigned index=std::atoi(f.name+2);
 if((index>=313&&index<=346)||index==287||index==288||index==388||index==389)continue;
 if(native_graphics_bytes+f.size>80u*1024*1024)throw std::runtime_error("graphics_cache_budget");
 native_graphics[f.name]=NativeReadRom(f.name);native_graphics_bytes+=f.size;
}}
static const std::vector<uint8_t>* NativeGraphicsView(const std::string& name){auto it=native_graphics.find(name);return it==native_graphics.end()?nullptr:&it->second;}
static INT32 NativeInit(){try{native_failure.clear();upper_options.read();NativePreloadGraphics();BurnSetRefreshRate(59.63);
 // DrvInit calls MediaInit before the driver, when the previous/default rate can
 // still be 44.1 kHz. Anthology audio uses the same 48 kHz rate as SDL.
 nAudSampleRate[nAudSelect]=48000;nBurnSoundRate=48000;nBurnSoundLen=(48000*100+nBurnFPS/2)/nBurnFPS;
 native_game=std::make_unique<NativeGame>(NativeLoad,NativeGraphicsView);native_sound=std::make_unique<NativeSound>(NativeLoad,NativeMusicStream);
 std::fprintf(stderr,"Hyper resident graphics=%zu audio=%zu bytes\n",native_graphics_bytes,native_sound->audio_storage_bytes());
 if(std::getenv("UPPER_AUDIO_PACE_TRACE"))std::fprintf(stderr,"UPPER_QSOUND_CONFIG core_rate=%d frame_samples=%d refresh=%d/100\n",nBurnSoundRate,nBurnSoundLen,nBurnFPS);
 return 0;}catch(const std::exception& e){native_failure=e.what();std::fprintf(stderr,"Upper native initialization: %s\n",e.what());native_sound.reset();native_game.reset();native_graphics.clear();return 1;}}
static INT32 NativeExit(){if(native_game&&!native_game->save_settings())std::fprintf(stderr,"Upper native: could not save game settings/NVRAM\n");native_sound.reset();native_game.reset();native_graphics.clear();native_graphics_bytes=0;return 0;}
static INT32 NativeDraw(){if(!pBurnDraw||!native_game)return 0;native_game->render();
 static std::array<UINT32,65536> converted;static decltype(BurnHighCol) color_function=nullptr;static int color_bpp=0;
 if(color_function!=BurnHighCol||color_bpp!=nBurnBpp){for(unsigned c=0;c<65536;++c)converted[c]=BurnHighCol(((c>>11)&31)*255/31,((c>>5)&63)*255/63,(c&31)*255/31,0);color_function=BurnHighCol;color_bpp=nBurnBpp;}

 const auto& frame=native_game->video->frame;
 if(nBurnBpp==4){for(unsigned y=0;y<224;++y){auto* dst=reinterpret_cast<UINT32*>(pBurnDraw+y*nBurnPitch);for(unsigned x=0;x<384;++x)dst[x]=converted[frame[y*384+x]];}}
 else if(nBurnBpp==2){for(unsigned y=0;y<224;++y){auto* dst=reinterpret_cast<UINT16*>(pBurnDraw+y*nBurnPitch);for(unsigned x=0;x<384;++x)dst[x]=converted[frame[y*384+x]];}}
 else for(unsigned y=0;y<224;++y)for(unsigned x=0;x<384;++x){UINT32 color=converted[frame[y*384+x]];auto* p=pBurnDraw+y*nBurnPitch+x*nBurnBpp;p[0]=color;p[1]=color>>8;p[2]=color>>16;}
 return 0;
}
static INT32 NativeFrame(){if(NativeReset){NativeExit();if(NativeInit())return 1;}if(!native_failure.empty())return 1;
 try{native_game->board->new_frame();uint16_t pad[2]={0,0};static const uint16_t map[13]={0,0x800,0x1000,0x4000,0x8000,0x2000,0x80,0x10,8,0x40,0x20,2,0x100};
  for(unsigned p=0;p<2;++p)for(unsigned b=0;b<13;++b)if(NativeJoy[p][b])pad[p]|=map[b];NativeVerifyInput(pad);auto t0=std::chrono::steady_clock::now();auto before_instructions=native_game->instructions;unsigned restart=native_game->restart_audio;native_game->tick(pad[0],pad[1],NativeJoy[0][0],NativeJoy[1][0]);if(restart!=native_game->restart_audio){native_sound.reset();native_sound=std::make_unique<NativeSound>(NativeLoad,NativeMusicStream);}auto t1=std::chrono::steady_clock::now();if(!native_game->debug_mode)native_sound->tick(*native_game);auto t2=std::chrono::steady_clock::now();unsigned sound_rate=nBurnSoundRate>0?nBurnSoundRate:48000;if(native_game->debug_mode){if(pBurnSoundOut&&nBurnSoundLen>0)std::fill(pBurnSoundOut,pBurnSoundOut+nBurnSoundLen*2,0);}else native_sound->mix(nBurnSoundLen>0?pBurnSoundOut:nullptr,nBurnSoundLen>0?nBurnSoundLen:sound_rate/60,sound_rate);auto t3=std::chrono::steady_clock::now();if(pBurnDraw)NativeDraw();auto t4=std::chrono::steady_clock::now();native_frame_us[0]=native_us(t0,t1);native_frame_us[1]=native_us(t1,t2);native_frame_us[2]=native_us(t2,t3);native_frame_us[3]=native_us(t3,t4);NativeProfileFrame(before_instructions);NativeVerifyFrame();
  static const bool frame_trace=std::getenv("UPPER_FRAME_TRACE")!=nullptr;
  if(frame_trace&&native_us(t0,t4)>1000000.0/59.63)std::fprintf(stderr,"CPS2_FRAME %u total=%.2f game=%.2f update=%.2f front=%.2f instructions=%llu asset=%.2f bytes=%llu count=%u mix=%.2f draw=%.2f\n",native_game->frame,native_us(t0,t4)/1000,native_frame_us[0]/1000,native_game->tick_phase_us[0]/1000,native_game->tick_phase_us[1]/1000,(unsigned long long)(native_game->instructions-before_instructions),native_game->frame_asset_us/1000,(unsigned long long)native_game->frame_asset_bytes,native_game->frame_assets,native_frame_us[2]/1000,native_frame_us[3]/1000);
  return 0;
 }catch(const std::exception& e){native_failure=e.what();std::fprintf(stderr,"Upper native frame %u: %s\n",native_game->frame,e.what());return 1;}}
static INT32 NativeScan(INT32,INT32* minimum){if(minimum)*minimum=0x029744;return 1;}
struct BurnDriver BurnDrvSfa3upn={
 "sfa3upn",NULL,NULL,NULL,"2026",
 "Street Fighter Alpha 3 Upper (USA, native reconstruction)\0",NULL,"Capcom / native reconstruction by Jayde and Brodie","Expanded CPS2",
 NULL,NULL,NULL,NULL,BDF_GAME_WORKING|BDF_HACK|BDF_RUNAHEAD_DISABLED,2,HARDWARE_CAPCOM_CPS2,GBF_VSFIGHT,FBF_SF,
 NativeGetZipName,Sfa3upnRomInfo,Sfa3upnRomName,NULL,NULL,NULL,NULL,NativeUpperInputInfo,NULL,
 NativeInit,NativeExit,NativeFrame,NativeDraw,NativeScan,&NativeRecalc,0x1000,384,224,4,3
};
