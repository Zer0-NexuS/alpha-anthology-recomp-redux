/* MAX's full-buffer ATRAC3+ services. Native codec; no PSP CPU execution.
 * ABI/container reference: pinned PPSSPP sceAtrac.cpp and AtracTrack.cpp.
 * Streaming and other codec formats remain strict, outside this adapter. */
#include "max_psp_firmware.h"
#include <psprecomp/hle.h>
#include <psprecomp/recomp_rt.h>
#include "../third_party/atrac-standalone/at3_decoders.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <memory>
#include <string_view>
#include <vector>

namespace {
constexpr uint32_t badId=0x80630005u,noId=0x80630003u,formatError=0x80630006u;
constexpr uint32_t badParams=0x80630008u,small=0x80630011u,finished=0x80630024u;
constexpr uint32_t badAddress=0x800200D3u,frameSamples=2048;
constexpr uint32_t maxTrackBytes=2*1024*1024;
constexpr char silenceHeader[]="ALPHA-MAX-OPTIONAL-BGM-SILENCE";
uint64_t decodeCalls,outputSamples,nonzeroSamples;
int hexDigit(char digit){
    if(digit>='0'&&digit<='9')return digit-'0';
    if(digit>='a'&&digit<='f')return digit-'a'+10;
    return -1;
}
int optionalMusic(const char *name,psp_io_virtual_file *file){
    std::string_view path(name);
    constexpr std::string_view prefix="disc0:/PSP_GAME/USRDIR/usa/bgm/p0";
    if(!path.starts_with(prefix))return 0;
    path.remove_prefix(prefix.size());
    if(path.size()!=7||path.substr(2)!="0.at3")return 0;
    const int hi=hexDigit(path[0]),lo=hexDigit(path[1]);
    if(hi<0||lo<0||hi*16+lo>50)return 0;
    // The game retries missing BGM reads during stage loading. Its original
    // loader requests the known track length before starting the decoder.
    *file={silenceHeader,sizeof silenceHeader,maxTrackBytes};
    return 1;
}
uint16_t u16(const uint8_t *p){return uint16_t(p[0])|(uint16_t(p[1])<<8);}
uint32_t u32(const uint8_t *p){return uint32_t(p[0])|(uint32_t(p[1])<<8)|(uint32_t(p[2])<<16)|(uint32_t(p[3])<<24);}
bool is(const uint8_t *p,const char *s){return !std::memcmp(p,s,4);}
struct Track {
    std::vector<uint8_t> bytes;
    uint32_t offset=0,length=0,block=0,channels=0,skip=0,count=0;
    int32_t loopStart=-1,loopEnd=-1,loops=0;
    uint32_t position=0,nextFrame=~0u;
    bool silent=false;
    int32_t error=0;
    ATRAC3PContext *decoder=nullptr;
    std::array<float,4096> left{},right{};
    ~Track(){if(decoder)atrac3p_free(decoder);}
    uint32_t parse(const uint8_t *data,uint32_t capacity){
        if(capacity>=sizeof silenceHeader&&!std::memcmp(data,silenceHeader,sizeof silenceHeader)){
            silent=true;channels=2;count=frameSamples*32;
            loopStart=0;loopEnd=int32_t(count)-1;
            return 0;
        }
        if(capacity<72)return small;
        if(!is(data,"RIFF")||!is(data+8,"WAVE"))return formatError;
        uint64_t size=uint64_t(u32(data+4))+8;
        if(size>capacity || size<72 || size>maxTrackBytes)return small;
        bool fmt=false,fact=false,haveData=false;uint32_t factSkip=0;int32_t rawLoopStart=-1,rawLoopEnd=-1;
        for(uint64_t at=12;at+8<=size;){
            auto p=data+at;uint32_t n=u32(p+4);at+=8;
            if(uint64_t(n)>size-at)return small;
            const uint8_t *body=data+at;
            if(is(p,"fmt ")){
                if(fmt||n<52||u16(body)!=0xFFFE||u32(body+4)!=44100)return formatError;
                channels=u16(body+2);block=u16(body+12);
                static constexpr uint8_t guid[]{0xBF,0xAA,0x23,0xE9,0x58,0xCB,0x71,0x44,0xA1,0x19,0xFF,0xFA,0x01,0xE4,0xCE,0x62};
                if((channels!=1&&channels!=2)||!block||block>4096||std::memcmp(body+24,guid,16))return formatError;
                fmt=true;
            }else if(is(p,"fact")){
                if(fact||n<8)return formatError;
                count=u32(body);factSkip=u32(body+4);fact=true;
            }else if(is(p,"smpl")){
                if(n<36)return formatError;
                uint32_t loops=u32(body+28);
                if(loops>1||uint64_t(36)+24*loops>n)return formatError;
                if(loops){rawLoopStart=int32_t(u32(body+44));rawLoopEnd=int32_t(u32(body+48));}
            }else if(is(p,"data")){
                if(haveData)return formatError;offset=uint32_t(at);length=n;haveData=true;
            }
            at+=uint64_t(n)+(n&1u);
        }
        if(!fmt||!fact||!haveData||!count||factSkip>8192||length%block)return formatError;
        skip=factSkip+0x170;
        if(uint64_t(skip)+count>uint64_t(length/block)*frameSamples)return badParams;
        if(rawLoopStart>=0){
            loopStart=int32_t(int64_t(rawLoopStart)-factSkip);loopEnd=int32_t(int64_t(rawLoopEnd)-factSkip);
            if(loopStart<0||loopEnd<loopStart||uint32_t(loopEnd)>=count)return badParams;
        }
        bytes.assign(data,data+size);bytes.resize(size+32,0);
        int alignment=int(block);decoder=atrac3p_alloc(channels,&alignment);
        if(!decoder||alignment!=int(block))return badParams;
        return 0;
    }
    bool packet(uint32_t index,int &samples){
        if(index>=length/block){error=-1;return false;}
        float *planes[]{left.data(),right.data()};
        int result=atrac3p_decode_frame(decoder,planes,&samples,bytes.data()+offset+uint64_t(index)*block,block);
        error=result<0?result:0;
        return result>=0&&samples==int(frameSamples);
    }
    bool prepare(uint32_t index){
        if(nextFrame==index)return true;
        atrac3p_flush_buffers(decoder);
        for(uint32_t at=index>2?index-2:0;at<index;++at){int samples=0;if(!packet(at,samples))return false;}
        nextFrame=index;return true;
    }
};
std::array<std::unique_ptr<Track>,2> tracks;
Track *track(){uint32_t id=psp_arg(0);return id<tracks.size()?tracks[id].get():nullptr;}
bool out(uint32_t p,uint32_t n){return p&&psp_mem_ptr(p,n);}
void setData(){
    uint32_t at=psp_arg(0),size=psp_arg(1);
    if(!out(at,size)||size>maxTrackBytes){psp_ret(badAddress);return;}
    unsigned id=0;while(id<tracks.size()&&tracks[id])++id;
    if(id==tracks.size()){psp_ret(noId);return;}
    auto t=std::make_unique<Track>();uint32_t result=t->parse(static_cast<const uint8_t *>(psp_mem_ptr(at,size)),size);
    if(result){psp_ret(result);return;}
    if(t->silent)std::fprintf(stderr,"MAX optional BGM is absent; using silent playback\n");
    else std::fprintf(stderr,"MAX ATRAC id=%u channels=%u block=%u samples=%u skip=%u loop=%d..%d\n",id,t->channels,t->block,t->count,t->skip,t->loopStart,t->loopEnd);
    tracks[id]=std::move(t);psp_ret(id);
}
int16_t pcm(float value){return value>=1?32767:value<=-1?-32767:int16_t(value*32767);}
void decode(){
    Track *t=track();if(!t){psp_ret(badId);return;}
    uint32_t destination=psp_arg(1),num=psp_arg(2),done=psp_arg(3),remaining=psp_arg(4);
    if(!out(num,4)||!out(done,4)||!out(remaining,4)||(destination&&!out(destination,frameSamples*4))){psp_ret(badAddress);return;}
    psp_write32(num,0);psp_write32(done,0);psp_write32(remaining,~0u);
    if(t->position>=t->count-1&&t->loops==0){psp_write32(done,1);psp_ret(finished);return;}
    uint32_t raw=t->position+t->skip,index=raw/frameSamples,skip=raw%frameSamples;
    uint32_t n=std::min(frameSamples-skip,t->count-t->position);
    if(!t->silent){
        int samples=0;if(!t->prepare(index)||!t->packet(index,samples)){psp_ret(0x80630002u);return;}
        t->nextFrame=index+1;
    }
    for(uint32_t i=0;i<n;++i){
        int16_t l=pcm(t->left[skip+i]),r=pcm(t->channels==2?t->right[skip+i]:t->left[skip+i]);
        if(destination){psp_write16(destination+4*i,uint16_t(l));psp_write16(destination+4*i+2,uint16_t(r));}
        nonzeroSamples+=(l!=0)+(r!=0);
    }
    ++decodeCalls;outputSamples+=n;t->position+=n;psp_write32(num,n);
    bool end=t->position>=t->count-1;
    if(t->loops&&(end||t->position>uint32_t(t->loopEnd))){
        t->position=uint32_t(t->loopStart);t->nextFrame=~0u;if(t->loops>0)--t->loops;
    }else if(end)psp_write32(done,1);
    psp_ret(0);
}
void release(){if(!track()){psp_ret(badId);return;}tracks[psp_arg(0)].reset();psp_ret(0);}
void remain(){if(!track()){psp_ret(badId);return;}if(!out(psp_arg(1),4)){psp_ret(badAddress);return;}psp_write32(psp_arg(1),~0u);psp_ret(0);}
void second(){if(!track()){psp_ret(badId);return;}if(!out(psp_arg(1),4)||!out(psp_arg(2),4)){psp_ret(badAddress);return;}psp_write32(psp_arg(1),0);psp_write32(psp_arg(2),0);psp_ret(0x80630022u);}
void soundSample(){
    Track *t=track();if(!t){psp_ret(badId);return;}
    uint32_t values[]{t->count-1,uint32_t(t->loopStart),uint32_t(t->loopEnd)};
    for(int i=0;i<3;++i)if(psp_arg(i+1)){if(!out(psp_arg(i+1),4)){psp_ret(badAddress);return;}psp_write32(psp_arg(i+1),values[i]);}psp_ret(0);
}
void loop(){Track *t=track();if(!t){psp_ret(badId);return;}if(t->loopStart<0){psp_ret(0x80630021u);return;}t->loops=int32_t(psp_arg(1));psp_ret(0);}
void error(){Track *t=track();if(!t){psp_ret(badId);return;}if(!out(psp_arg(1),4)){psp_ret(badAddress);return;}psp_write32(psp_arg(1),uint32_t(t->error));psp_ret(0);}
}
extern "C" void alpha_max_atrac_register(void){
    for(auto &t:tracks)t.reset();decodeCalls=outputSamples=nonzeroSamples=0;
    psp_io_set_missing_file(optionalMusic);
    psp_hle_register(0x7A20E7AFu,"sceAtrac3plus","sceAtracSetDataAndGetID",setData);
    psp_hle_register(0x6A8C3CD5u,"sceAtrac3plus","sceAtracDecodeData",decode);
    psp_hle_register(0x61EB33F5u,"sceAtrac3plus","sceAtracReleaseAtracID",release);
    psp_hle_register(0x9AE849A7u,"sceAtrac3plus","sceAtracGetRemainFrame",remain);
    psp_hle_register(0x83E85EA0u,"sceAtrac3plus","sceAtracGetSecondBufferInfo",second);
    psp_hle_register(0xA2BBA8BEu,"sceAtrac3plus","sceAtracGetSoundSample",soundSample);
    psp_hle_register(0x868120B5u,"sceAtrac3plus","sceAtracSetLoopNum",loop);
    psp_hle_register(0xE88F759Bu,"sceAtrac3plus","sceAtracGetInternalErrorInfo",error);
}
extern "C" void alpha_max_atrac_stats(uint64_t *calls,uint64_t *samples,uint64_t *nonzero){*calls=decodeCalls;*samples=outputSamples;*nonzero=nonzeroSamples;}
