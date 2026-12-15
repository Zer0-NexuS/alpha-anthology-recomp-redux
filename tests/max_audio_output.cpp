#include "../src/max_audio_output.h"
#include <psprecomp/hle.h>
#include <algorithm>
#include <array>
#include <cstdio>
#include <cstdlib>

static unsigned checks;
#define CHECK(c) do{++checks;if(!(c)){fprintf(stderr,"MAX SDL audio check %u line %d: %s\n",checks,__LINE__,#c);exit(1);}}while(0)
static uint32_t call(uint32_t nid,uint32_t a,uint32_t b=0,uint32_t c=0,uint32_t d=0){psp_cpu.r[4]=a;psp_cpu.r[5]=b;psp_cpu.r[6]=c;psp_cpu.r[7]=d;psp_hle_call(nid);return psp_cpu.r[2];}
int main(){
    CHECK(SDL_Init(0));CHECK(psp_mem_init()==0);psp_cpu_reset();psp_hle_init();
    {
        alpha::MaxAudioOutput audio(false);audio.attach();const uint32_t p=0x08801000;
        for(unsigned i=0;i<64;++i){psp_write16(p+4*i,uint16_t(int16_t(-20000)));psp_write16(p+4*i+2,30000);}
        CHECK(call(0x5EC81C55,2,64,0)==2);CHECK(call(0xE2D56B2D,2,0x4000,0xFFFF,p)==64);
        CHECK(call(0xB011922F,2)==64);CHECK(SDL_FlushAudioStream(audio.stream(2)));
        std::array<int16_t,128> pcm{};CHECK(SDL_GetAudioStreamData(audio.stream(2),pcm.data(),sizeof pcm)==sizeof pcm);
        for(unsigned i=0;i<64;++i){CHECK(pcm[2*i]==-10000);CHECK(pcm[2*i+1]==32767);}
        CHECK(call(0xB011922F,2)==0);CHECK(SDL_GetAudioStreamQueued(audio.stream(1))==0);
        CHECK(call(0x95FD0C2D,2,0x10)==0);for(unsigned i=0;i<64;++i)psp_write16(p+2*i,uint16_t(int16_t(-1234)));
        CHECK(call(0xE2D56B2D,2,0x8000,0x8000,p)==64);CHECK(SDL_FlushAudioStream(audio.stream(2)));
        CHECK(SDL_GetAudioStreamData(audio.stream(2),pcm.data(),sizeof pcm)==sizeof pcm);for(auto sample:pcm)CHECK(sample==-1234);
        CHECK(call(0xE2D56B2D,2,0x8000,0x8000,p)==64);CHECK(call(0xB011922F,2)==64);audio.clear();CHECK(call(0xB011922F,2)==0);
        CHECK(call(0x95FD0C2D,2,0)==0);
        for(unsigned i=0;i<64;++i){psp_write16(p+4*i,uint16_t(int16_t(-20000)));psp_write16(p+4*i+2,30000);}
        audio.mono(true);CHECK(call(0xE2D56B2D,2,0x8000,0x8000,p)==64);CHECK(SDL_FlushAudioStream(audio.stream(2)));
        CHECK(SDL_GetAudioStreamData(audio.stream(2),pcm.data(),sizeof pcm)==sizeof pcm);for(auto sample:pcm)CHECK(sample==5000);
        CHECK(audio.blocks()==4);CHECK(audio.frames()==256);CHECK(audio.nonzero()==512);audio.mono(false);
        audio.gain(50);CHECK(SDL_GetAudioStreamGain(audio.stream(2))==0.5f);audio.gain(0);CHECK(SDL_GetAudioStreamGain(audio.stream(2))==0.0f);
        CHECK(audio.error().empty());audio.detach();CHECK(call(0xE2D56B2D,2,0x8000,0x8000,p)==64);CHECK(SDL_GetAudioStreamQueued(audio.stream(2))==0);
    }
    CHECK(psp_mem_bad_access==0);psp_mem_free();SDL_Quit();printf("MAX native SDL audio: %u PCM/channel/panning/gain checks passed; no physical-device claim\n",checks);
}
