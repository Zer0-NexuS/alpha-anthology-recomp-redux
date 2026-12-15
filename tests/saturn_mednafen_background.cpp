// Developer-only execution of the original Mednafen VDP2 renderer.
// This executable is never linked into or shipped with the Windows player.
#include <mednafen/mednafen.h>
#include <mednafen/MThreading.h>
#include "ss.h"
#include "vdp2_render.h"
#include <array>
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <mutex>
#include <thread>
namespace Mednafen {namespace Time {void SleepMS(unsigned ms){std::this_thread::sleep_for(std::chrono::milliseconds(ms));}}}
namespace Mednafen {namespace MThreading {
struct Sem {std::mutex mutex;std::condition_variable wake;unsigned count=0;};
struct Thread {std::thread thread;int result=0;};
Sem* Sem_Create(){return new Sem;}
void Sem_Destroy(Sem* s)noexcept{delete s;}
bool Sem_Post(Sem* s)noexcept{{std::lock_guard<std::mutex> lock(s->mutex);++s->count;}s->wake.notify_one();return true;}
bool Sem_Wait(Sem* s)noexcept{std::unique_lock<std::mutex> lock(s->mutex);s->wake.wait(lock,[&]{return s->count;});--s->count;return true;}
bool Sem_TimedWait(Sem* s,unsigned ms)noexcept{std::unique_lock<std::mutex> lock(s->mutex);if(!s->wake.wait_for(lock,std::chrono::milliseconds(ms),[&]{return s->count;}))return false;--s->count;return true;}
Thread* Thread_Create(int(*fn)(void*),void *data,const char*){auto *t=new Thread;t->thread=std::thread([=]{t->result=fn(data);});return t;}
void Thread_Wait(Thread* t,int *result){t->thread.join();if(result)*result=t->result;delete t;}
uint64 Thread_SetAffinity(Thread*,uint64){return 0;}
}}
int main(int argc,char **argv){
 using namespace Mednafen;using namespace MDFN_IEN_SS;
 if(argc!=3)return 2;std::ifstream input(argv[1],std::ios::binary);char magic[8];input.read(magic,8);if(std::memcmp(magic,"AV2SNAP1",8))return 2;
 std::array<uint32,800> regs{};std::array<uint8,524288> vram{};std::array<uint8,4096> cram{};
 input.read(reinterpret_cast<char*>(regs.data()),sizeof(regs));input.read(reinterpret_cast<char*>(vram.data()),vram.size());input.read(reinterpret_cast<char*>(cram.data()),cram.size());if(!input)return 2;
 const unsigned width=regs[786],height=regs[787];if(width!=352||height!=224)return 2;
 std::vector<uint32> pixels(704*480);std::array<int32,480> widths{};
 MDFN_Surface surface;surface.pixels=pixels.data();surface.pixels_is_external=true;surface.w=704;surface.h=480;surface.pitchinpix=704;surface.format=MDFN_PixelFormat(MDFN_COLORSPACE_RGB,4,16,8,0,24);
 EmulateSpecStruct espec{};espec.surface=&surface;espec.LineWidths=widths.data();const std::vector<InputPortInfoStruct> ports{};const std::vector<CheatFormatStruct> formats{};const CheatInfoStruct cheats{.CheatFormatInfo=formats};MDFNGI info{.PortInfo=ports,.CheatInfo=cheats};
 VDP2REND_Init(false,0);VDP2REND_Reset(true);VDP2REND_SetGetVideoParams(&info,false,0,223,true,false);VDP2REND_SetLayerEnableMask(regs[260]&0x1f);
 for(unsigned off=0;off<512;off+=2)VDP2REND_Write16_DB(0x180000+off,uint16(regs[off/2]));
 for(unsigned off=0;off<vram.size();off+=2)VDP2REND_Write16_DB(off,uint16(vram[off]<<8|vram[off+1]));
 for(unsigned off=0;off<cram.size();off+=2)VDP2REND_Write16_DB(0x100000+off,uint16(cram[off]<<8|cram[off+1]));
 VDP2REND_StartFrame(&espec,true,-1);
 for(unsigned y=0;y<height;++y){auto *lib=VDP2REND_GetLIB(y);std::memset(lib,0,sizeof(*lib));lib->win_ymet[0]=lib->win_ymet[1]=true;VDP2REND_DrawLine(int(y),y,false);}
 VDP2REND_EndFrame();VDP2REND_Kill();
 std::ofstream output(argv[2],std::ios::binary);output<<"P6\n"<<width<<' '<<height<<"\n255\n";
 for(unsigned y=0;y<height;++y){if(widths[y]!=int32(width))return 3;for(unsigned x=0;x<width;++x){uint32 c=pixels[y*704+x];char rgb[]{char(c>>16),char(c>>8),char(c)};output.write(rgb,3);}}
 if(!output)return 2;std::printf("{\"completed\":true,\"reference\":\"Original Mednafen 1.32.1 VDP2 renderer\",\"width\":%u,\"height\":%u,\"player_renderer\":false,\"full_emulator_boot\":false}\n",width,height);return 0;
}
