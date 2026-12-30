// Adapted from the user-supplied Hyper_68K_Source_Checkpoint_01.zip.
// Original decoder, envelopes and mixer retained; native board/snapshot adapters are project-owned.
// Source reference SHA-256: 77c0118ccd9214d85101fb417ba9df442d20cc0e9fa590bd001264a4e66d8107
#pragma once
#include "native_opus_stream.h"
#include <cmath>
#include <map>
#include "../third_party/hyper_checkpoint_reference/windows_port/native_stream.hpp"
#include "../third_party/cps2recomp/runtime/state.h"
#include <functional>
#include <algorithm>
#include <vector>
#include <stdexcept>
#include <cstring>
#include <cstdio>
#include <cstdlib>
#include <array>
#include <span>
namespace alpha::hyper_backend {
// Native output device for Anthology's original sound mailbox. Original ADX
// and Sony ADPCM assets stay compressed in the ROM and are decoded on demand.
// Decoder regression compares declared PCM samples against FFmpeg and checks
// repeated loop predictor histories using the original compressed recordings.
class NativeSound {
 friend struct NativeSoundTest;
 using Bytes=std::vector<uint8_t>;using Loader=std::function<std::vector<uint8_t>(const std::string&)>;
 struct Wave{std::vector<int16_t> pcm;unsigned rate=48000,channels=1,loop_start=0,loop_end=0;bool loop=false;Bytes compressed;std::shared_ptr<NativeAudioStream> source;std::shared_ptr<alpha::MusicPcmStream> compact;unsigned start=0,samples=0;int c1=0,c2=0;};
 struct Cue{unsigned wave=65535,volume=127,adsr1=0,adsr2=0,next=0,pan=0,channel=0;};
 struct Bank{struct Source{unsigned first,last,rate;bool loop;};Bytes compressed;std::vector<Cue> cues;std::vector<Source> sources;std::vector<std::shared_ptr<Wave>> waves;};
 // Each streamed ADX voice retains only one 32-sample block and loop predictors.
 struct Stream{int h1[2]={},h2[2]={},loop1[2]={},loop2[2]={};int block=-1;int16_t pcm[64]={};bool saved=false;};
 struct Envelope{
  unsigned a=0,b=0,phase=0,counter=0,clock=0;int level=0;
  int advance(unsigned rate){
   clock+=48000;
   while(clock>=rate){clock-=rate;if(phase==4)break;
    unsigned shift,step;bool falling,exponential;
    if(phase==0){shift=(a>>10)&31;step=(a>>8)&3;falling=false;exponential=a&0x8000;}
    else if(phase==1){shift=(a>>4)&15;step=0;falling=true;exponential=true;}
    else if(phase==2){shift=(b>>8)&31;step=(b>>6)&3;falling=b&0x4000;exponential=b&0x8000;}
    else{shift=b&31;step=0;falling=true;exponential=b&32;}
    unsigned period=shift>11?1u<<std::min(15u,shift-11):1;
    int delta=(falling?int(step)-8:7-int(step))*int(shift<11?1u<<(11-shift):1);
    if(exponential){if(falling)delta=(delta*level)>>15;else if(level>0x6000)period=std::min(32768u,period*4);}
    if(++counter>=period){counter=0;level=std::max(0,std::min(32767,level+delta));}
    if(phase==0&&level==32767){phase=1;counter=0;}
    else if(phase==1&&level<=int(((a&15)+1)*2048)){phase=2;counter=0;}
    else if(phase>=2&&falling&&!level)phase=4;
   }return level;
  }
 };
 struct Voice{std::shared_ptr<Wave> wave;uint64_t position=0;unsigned volume=127,pan=128;int role=0,channel=-1;bool loop=false;Stream stream;Envelope envelope;unsigned gain=65535,fade_start=65535,fade_target=65535,fade=0,fade_total=0;bool stop_after_fade=false;};
 using StreamLoader=std::function<std::shared_ptr<NativeAudioStream>(const std::string&)>;
 Loader load;StreamLoader stream_load;std::map<unsigned,std::shared_ptr<Bank>> banks;std::map<unsigned,std::shared_ptr<Wave>> announcers;std::vector<Voice> voices;Bytes announcer_data;
 std::map<unsigned,std::shared_ptr<Wave>> music;std::vector<unsigned> music_order,bank_order;std::vector<int32_t> accumulator;
 struct MaxVoice {unsigned fighter;std::shared_ptr<Wave> wave;};
 std::map<unsigned,MaxVoice> maxVoices;
 unsigned music_gain=65535;
 static uint32_t be32(const Bytes& b,unsigned a){return(uint32_t(b.at(a))<<24)|(uint32_t(b.at(a+1))<<16)|(uint32_t(b.at(a+2))<<8)|b.at(a+3);}
 static uint32_t le32(const Bytes& b,unsigned a){return b.at(a)|(uint32_t(b.at(a+1))<<8)|(uint32_t(b.at(a+2))<<16)|(uint32_t(b.at(a+3))<<24);}
 static unsigned be16(const Bytes& b,unsigned a){return(b.at(a)<<8)|b.at(a+1);}static unsigned le16(const Bytes& b,unsigned a){return b.at(a)|(b.at(a+1)<<8);}
 static int16_t clip(int n){return std::max(-32768,std::min(32767,n));}
 static std::shared_ptr<Wave> adx(Bytes bytes,std::shared_ptr<NativeAudioStream> source={}){
  if(bytes.size()<24||be16(bytes,0)!=0x8000||bytes[4]!=3||bytes[5]!=18||bytes[6]!=4)throw std::runtime_error("ADX_header");
  auto wave=std::make_shared<Wave>();wave->channels=bytes[7];wave->rate=be32(bytes,8);wave->samples=be32(bytes,12);wave->start=be16(bytes,2)+4;
  if(!wave->channels||wave->channels>2||!wave->rate||!wave->samples||wave->samples>48000*600)throw std::runtime_error("ADX_dimensions");
  if(uint64_t(wave->start)+uint64_t((wave->samples+31)/32)*wave->channels*18>(source?source->size():bytes.size()))throw std::runtime_error("ADX_size");
  if(bytes[18]==4&&wave->start>=56&&be32(bytes,36)==1){wave->loop=true;wave->loop_start=be32(bytes,40);wave->loop_end=be32(bytes,48);}else wave->loop_end=wave->samples;
  if(wave->loop_start>=wave->loop_end||wave->loop_end>wave->samples)throw std::runtime_error("ADX_loop");
  double aa=std::sqrt(2.0)-std::cos(2.0*3.14159265358979323846*be16(bytes,16)/wave->rate),bb=std::sqrt(2.0)-1.0,cc=(aa-std::sqrt((aa+bb)*(aa-bb)))/bb;
  wave->c1=int(std::lrintf(float(cc*8192.0)));wave->c2=int(std::lrintf(float(-cc*cc*4096.0)));wave->compact=std::dynamic_pointer_cast<alpha::MusicPcmStream>(source);wave->compressed=std::move(bytes);wave->source=std::move(source);return wave;
 }
 static const int16_t* streamed(Wave& w,Stream& s,unsigned sample){
  if(w.compact)return w.compact->pcmFrame(sample);
  unsigned block=sample/32;
  if(int(block)!=s.block){
   if(int(block)!=s.block+1){if(block==w.loop_start/32&&s.saved){for(unsigned c=0;c<2;++c){s.h1[c]=s.loop1[c];s.h2[c]=s.loop2[c];}}else throw std::runtime_error("ADX_stream_seek");}
   if(block==w.loop_start/32&&!s.saved){for(unsigned c=0;c<2;++c){s.loop1[c]=s.h1[c];s.loop2[c]=s.h2[c];}s.saved=true;}
   unsigned at=w.start+block*w.channels*18;uint8_t encoded[36];const uint8_t* data;
   if(w.source){w.source->read(at,encoded,w.channels*18);data=encoded;}else data=w.compressed.data()+at;
   for(unsigned c=0;c<w.channels;++c){const auto* p=data+c*18;int scale=(p[0]<<8)|p[1];if(scale&0x8000)throw std::runtime_error("ADX_early_end");
    for(unsigned i=0;i<32;++i){int nibble=(p[2+i/2]>>(i%2?0:4))&15;if(nibble&8)nibble-=16;int v=clip(nibble*scale+((w.c1*s.h1[c]+w.c2*s.h2[c])>>12));s.h2[c]=s.h1[c];s.h1[c]=v;s.pcm[i*w.channels+c]=v;}}
   s.block=block;
  }return s.pcm+(sample%32)*w.channels;
 }
 static std::shared_ptr<Wave> vag(const Bytes& bytes,unsigned first,unsigned last,unsigned rate,bool loop){
  static constexpr int filters[5][2]={{0,0},{60,0},{115,-52},{98,-55},{122,-60}};
  auto wave=std::make_shared<Wave>();wave->rate=rate;wave->loop=loop;int h1=0,h2=0;
  for(unsigned at=first;at+16<=last;at+=16){unsigned shift=bytes.at(at)&15,filter=bytes.at(at)>>4,flags=bytes.at(at+1);if(filter>=5||shift>12)throw std::runtime_error("VAG_block");if(flags&4)wave->loop_start=wave->pcm.size();
   for(unsigned i=0;i<28;++i){int nibble=(bytes.at(at+2+i/2)>>(i%2?4:0))&15;if(nibble&8)nibble-=16;int v=flags<7?(nibble*4096>>shift)+(h1*filters[filter][0]+h2*filters[filter][1])/64:0;h2=h1;h1=v;wave->pcm.push_back(clip(v));}
   if(flags&1){wave->loop=wave->loop&&(flags&2);break;}}
  wave->loop_end=wave->pcm.size();if(!wave->loop_end||!rate)throw std::runtime_error("VAG_empty");return wave;
 }
 std::shared_ptr<Bank> bank(unsigned id){auto found=banks.find(id);if(found!=banks.end()){bank_order.erase(std::remove(bank_order.begin(),bank_order.end(),id),bank_order.end());bank_order.push_back(id);return found->second;}
  char name[24];std::snprintf(name,sizeof(name),"X_%04u.raw",id);auto b=load(name);if(b.size()<40||std::memcmp(b.data(),"MOMO",4))throw std::runtime_error("MOMO_header");
  unsigned hd=le32(b,8),bd=le32(b,16),bdsize=le32(b,20),records=le32(b,32),recsize=le32(b,36);
  unsigned prog=hd+le32(b,hd+0x24),sset=hd+le32(b,hd+0x28),smpl=hd+le32(b,hd+0x2c),vagi=hd+le32(b,hd+0x30),count=le32(b,vagi+12);
  if(le32(b,vagi+16+count*4))++count;std::vector<unsigned> offsets;for(unsigned i=0;i<count;++i)offsets.push_back(le32(b,vagi+le32(b,vagi+16+i*4)));if(offsets.back()==bdsize){offsets.pop_back();--count;}
  auto result=std::make_shared<Bank>();for(unsigned i=0;i<count;++i){unsigned a=vagi+le32(b,vagi+16+i*4),end=bdsize;for(unsigned j=i+1;j<count;++j)if(offsets[j]>offsets[i]){end=offsets[j];break;}result->waves.push_back(nullptr);result->sources.push_back({bd+offsets[i],bd+end,le16(b,a+4),bool(b.at(a+6)&1)});}
  for(unsigned i=0;i<recsize/16;++i){unsigned r=records+i*16,w=65535,adsr1=0,adsr2=0;if(b.at(r)){unsigned pr=prog+le32(b,prog+16+b.at(r+8)*4),key=b.at(r+9)+12;
    for(unsigned j=0;j<b.at(pr+4);++j){unsigned tone=pr+le32(b,pr)+j*20;if(b.at(tone+2)<=key&&key<=b.at(tone+3)){unsigned ss=sset+le32(b,sset+16+le16(b,tone)*4),sm=smpl+le32(b,smpl+16+le16(b,ss+4)*4);w=le16(b,sm);adsr1=le16(b,sm+18);adsr2=le16(b,sm+20);break;}}if(w>=count)throw std::runtime_error("MOMO_cue");}result->cues.push_back({w,b.at(r+5),adsr1,adsr2,b.at(r+3),b.at(r+4),b.at(r+14)});}
  result->compressed=std::move(b);banks[id]=result;bank_order.push_back(id);return result;
 }
 void stop(int role){voices.erase(std::remove_if(voices.begin(),voices.end(),[&](const Voice& v){return role<0||v.role==role;}),voices.end());}
 void start(std::shared_ptr<Wave> wave,unsigned volume,unsigned pan,int role,bool once,int channel=-1,unsigned adsr1=0,unsigned adsr2=0){
  if(role)stop(role);
  if(channel>=0)voices.erase(std::remove_if(voices.begin(),voices.end(),[&](const Voice& v){return v.role==0&&v.channel==channel;}),voices.end());
  if(!volume)return;
  if(voices.size()>=48){auto old=std::find_if(voices.begin(),voices.end(),[](const Voice& v){return !v.role;});if(old!=voices.end())voices.erase(old);else return;}
  Voice v;v.wave=wave;v.volume=std::min(volume,255u);v.pan=std::min(pan,255u);v.role=role;v.channel=channel;v.loop=wave->loop&&!once;v.envelope.a=adsr1;v.envelope.b=adsr2;if(role==1)v.gain=music_gain;voices.push_back(std::move(v));
 }
 void effect(unsigned id,unsigned index,unsigned volume,unsigned pan,unsigned channel){
  ++effect_commands;auto b=bank(id);
  // Original registration at 0x151f40 copies MOMO bytes 4/14/3 as
  // pan override, channel offset, and linked cue. Dispatch is at 0x152120.
  // Linked layers make the stereo pair on consecutive sequencer channels.
  for(unsigned layer=0;layer<128;++layer){if(index>=b->cues.size())throw std::runtime_error("sound_cue_range");auto c=b->cues[index];
   unsigned cp=c.pan&128?std::min(255u,(c.pan&127)*2):pan;
   if(c.wave!=65535){auto& wave=b->waves.at(c.wave);if(!wave){auto& src=b->sources.at(c.wave);wave=vag(b->compressed,src.first,src.last,src.rate,src.loop);}start(wave,volume*c.volume/127,cp,0,false,((c.channel==255?0:c.channel)+channel+layer)&127,c.adsr1,c.adsr2);}
   if(!c.next)break;index=c.next;if(layer==127)throw std::runtime_error("MOMO_cycle");
  }
 }
 void fade(unsigned frames,unsigned target,bool all,bool stop_at_end){for(auto& v:voices)if(all||v.role==1){v.fade_start=v.gain;v.fade_target=target;v.fade=v.fade_total=frames;v.stop_after_fade=stop_at_end;}}
 static constexpr unsigned voice_banks[40]={314,315,316,317,318,319,320,321,322,323,324,325,326,327,328,329,330,331,318,331,320,332,333,314,334,335,336,337,338,339,333,333,340,341,342,343,316,332,344,314};
public:
 size_t audio_storage_bytes()const{size_t n=announcer_data.size();for(auto& p:music)n+=p.second->compressed.size()+(p.second->source?p.second->source->resident_bytes():0);for(auto& p:announcers)n+=p.second->compressed.size();for(auto& p:banks){n+=p.second->compressed.size();for(auto& w:p.second->waves)if(w)n+=w->pcm.size()*2;}return n;}
 bool hasMusic(unsigned id)const{return music.find(id)!=music.end();}
 unsigned active_voices()const{return voices.size();}unsigned looping_effects()const{unsigned n=0;for(auto& v:voices)n+=v.role==0&&v.loop;return n;}
 unsigned commands=0,unmapped=0,music_commands=0,effect_commands=0,announcer_commands=0;explicit NativeSound(Loader loader,StreamLoader streams={}):load(loader),stream_load(std::move(streams)){
  voices.reserve(48);accumulator.reserve(4096);announcer_data=load("X_0313.raw");
  // All character voices and common effects fit in a small resident cache.
  // Decode referenced waves before play so a fighter's first move cannot
  // trigger a ZIP read or ADPCM allocation on the game thread.
  for(unsigned id=314;id<=346;++id){auto b=bank(id);for(auto& cue:b->cues){
   if(cue.wave==65535||b->waves.at(cue.wave))continue;
   auto& src=b->sources.at(cue.wave);
   b->waves[cue.wave]=vag(b->compressed,src.first,src.last,src.rate,src.loop);
  }}
 }
 void loadMaxVoices(std::span<const uint8_t> bytes){
  if(bytes.size()<12||std::memcmp(bytes.data(),"HMAXVOC1",8))
   throw std::runtime_error("Invalid HYPER MAX voice header");
  auto number=[&](size_t at,unsigned size){
   uint32_t word=0;
   for(unsigned i=0;i<size;++i)word|=uint32_t(bytes[at+i])<<(8*i);
   return word;
  };
  const auto count=number(8,4);
  if(count!=143)throw std::runtime_error("Incomplete HYPER MAX voice bank");
  size_t at=12;
  for(unsigned cue=0;cue<count;++cue){
   if(bytes.size()-at<12)throw std::runtime_error("Invalid HYPER MAX voice record");
   const auto command=number(at,2),fighter=number(at+2,1),rate=number(at+4,4),samples=number(at+8,4);
   at+=12;
   if(command<0x200||command>=0x700||(fighter!=0x26&&fighter!=0x27&&fighter!=0x2d&&fighter!=0x2e)||
      rate<11025||rate>48000||!samples||samples>(bytes.size()-at)/2)
    throw std::runtime_error("Invalid HYPER MAX voice dimensions");
   auto wave=std::make_shared<Wave>();
   wave->rate=rate;
   wave->loop_end=samples;
   wave->pcm.resize(samples);
   for(auto &sample:wave->pcm){sample=int16_t(number(at,2));at+=2;}
   if(!maxVoices.emplace(command,MaxVoice{fighter,std::move(wave)}).second)
    throw std::runtime_error("Duplicate HYPER MAX voice command");
  }
  if(at!=bytes.size())throw std::runtime_error("Trailing HYPER MAX voice data");
 }

 template<class Byte> void command(Byte byte,unsigned frame){if(byte(0xbe001f))return;unsigned command=(byte(0xbe0001)<<8)|byte(0xbe0003),param=(byte(0xbe0007)<<8)|byte(0xbe0009),pan=byte(0xbe000f);pan=pan>32?128:std::min(255u,pan*8);++commands;
  if(std::getenv("HYPER_AUDIO_TRACE")){unsigned at=0x5cb300+std::min(command,4607u)*8;std::fprintf(stderr,"SOUND %u %04x param=%04x pan=%u target=%u data=",frame,command,param,pan,byte(0xbe0005));for(unsigned i=0;i<8;++i)std::fprintf(stderr,"%02x",byte(at+i));std::fprintf(stderr," voices=%zu loops=%u\n",voices.size(),looping_effects());}
  if(!maxVoices.empty()){
   // The translated roster retains the donor's P2 command offset.
   for(unsigned side=0;side<2;++side){
    const unsigned offset=side*0x500;
    auto cue=maxVoices.find(command-offset);
    if(cue==maxVoices.end()||cue->second.fighter!=byte(0x19d0839+side))continue;
    ++effect_commands;
    start(cue->second.wave,127,pan,0,true,126+int(side));
    return;
   }
  }
  if(command>=0xff00){unsigned duration=param?std::max(1u,65535u/param):0,target=byte(0xbe0005)*65535u/255;
   switch(command){case 0xff00:stop(-1);music_gain=65535;break;case 0xff05:stop(1);stop(2);break;
    // Post-KO restores use FF06 with a nonzero target. Only a fade to
    // silence may dispose of the stream; otherwise its loop must survive.
    case 0xff06:case 0xff07:if(duration){music_gain=target;fade(duration,target,false,command==0xff06&&target==0);}break;
    case 0xff0c:case 0xff0d:if(duration){music_gain=command==0xff0c?65535:0;fade(duration,music_gain,true,false);}break;
    case 0xff02:if(param>=11&&param<=14){unsigned p=(param==12||param==14)?1:0,ch=byte(0x19d0839+p);if(ch<40)effect(voice_banks[ch],byte((param<=12?0x5d43a0:0x5d4380)+ch),100,pan,p);}break;default:break;}return;}
  if(command>=4608)return;unsigned at=0x5cb300+command*8,kind=byte(at)&127,index=byte(at+4),volume=byte(at+5),flags=byte(at+6);char name[32];
  if(kind==1){++music_commands;music_gain=65535;unsigned id=index+((flags&127)<<8);auto found=music.find(id);if(found==music.end()){std::snprintf(name,sizeof(name),"Y_%04u.adx",id);if(stream_load){auto source=stream_load(name);Bytes header(std::min(size_t(64),source->size()));source->read(0,header.data(),header.size());music[id]=adx(std::move(header),source);}else music[id]=adx(load(name));}music_order.erase(std::remove(music_order.begin(),music_order.end(),id),music_order.end());music_order.push_back(id);while(music_order.size()>2){music.erase(music_order.front());music_order.erase(music_order.begin());}start(music[id],volume,128,1,flags&128);}
  else if(kind==2){++announcer_commands;auto found=announcers.find(index);if(found==announcers.end()){if(announcer_data.empty())announcer_data=load("X_0313.raw");auto& afs=announcer_data;if(index>=be32(afs,4))throw std::runtime_error("announcer_range");unsigned off=be32(afs,8+index*8),size=be32(afs,12+index*8);if(uint64_t(off)+size>afs.size())throw std::runtime_error("announcer_size");announcers[index]=adx(Bytes(afs.begin()+off,afs.begin()+off+size));}start(announcers[index],volume,128,2,true);}
  else if(kind==3||kind==4)effect(kind==3?345:346,index,volume,pan,flags);
  else if(kind>=5&&kind<45)effect(voice_banks[kind-5],index,volume,pan,flags);
  else if(kind)++unmapped;
 }
 void mix(int16_t* output,unsigned samples,unsigned rate){if(!rate)return;if(output)std::fill(output,output+samples*2,0);accumulator.resize(samples*2);std::fill(accumulator.begin(),accumulator.end(),0);
  for(auto& v:voices){auto& w=*v.wave;uint64_t step=(uint64_t(w.rate)<<32)/rate;
   if(v.fade){--v.fade;v.gain=(uint64_t(v.fade_start)*v.fade+uint64_t(v.fade_target)*(v.fade_total-v.fade))/v.fade_total;}
   for(unsigned i=0;i<samples;++i){unsigned at=v.position>>32;if(at>=w.loop_end){if(!v.loop)break;v.position=(uint64_t(w.loop_start)<<32)+(v.position-(uint64_t(w.loop_end)<<32));at=v.position>>32;}if(at>=w.loop_end)break;
    int envelope=v.role?32767:v.envelope.advance(rate);if(!v.role&&v.envelope.phase==4)break;
    const int16_t* pcm=w.compressed.empty()?w.pcm.data()+at*w.channels:streamed(w,v.stream,at);
    int left=pcm[0],right=pcm[w.channels==2];unsigned lv=w.channels==2?128:std::min(128u,255-v.pan),rv=w.channels==2?128:std::min(128u,v.pan);
    unsigned volume=uint64_t(v.volume)*v.gain/65535;
    accumulator[i*2]+=int64_t(left)*volume*lv*envelope/(int64_t(127)*128*32767);accumulator[i*2+1]+=int64_t(right)*volume*rv*envelope/(int64_t(127)*128*32767);v.position+=step;
   }
  }
  voices.erase(std::remove_if(voices.begin(),voices.end(),[](const Voice& v){return(!v.loop&&(v.position>>32)>=v.wave->loop_end)||(!v.role&&v.envelope.phase==4)||(v.fade_total&&!v.fade&&v.stop_after_fade);}),voices.end());if(output)for(unsigned i=0;i<samples*2;++i)output[i]=clip(accumulator[i]);
 }
 // Project adapter: snapshots retain playback/predictor/envelope state, with
 // immutable assets identified by source bank and cue rather than host pointers.
 void serialize(cps2recomp::Archive& ar){
  ar.Mark(0x41505948); // HYPA
  ar.Pod(music_gain);ar.Pod(commands);ar.Pod(unmapped);ar.Pod(music_commands);
  ar.Pod(effect_commands);ar.Pod(announcer_commands);
  uint32_t count=voices.size();ar.Pod(count);ar.Check(count<=48&&music_gain<=65535);
  if(!ar.Ok())return;
  if(!ar.Saving())voices.clear();
  for(uint32_t n=0;n<count;++n){
   Voice incoming;Voice& v=ar.Saving()?voices[n]:incoming;
   std::array<uint32_t,3> key{};
   if(ar.Saving()){
    bool found=false;
    for(auto& p:music)if(p.second==v.wave){key={1,p.first,0};found=true;break;}
    if(!found)for(auto& p:announcers)if(p.second==v.wave){key={2,p.first,0};found=true;break;}
    if(!found)for(auto& p:banks){for(unsigned i=0;i<p.second->waves.size();++i)
     if(p.second->waves[i]==v.wave){key={0,p.first,i};found=true;break;}if(found)break;}
    if(!found)for(auto& p:maxVoices)if(p.second.wave==v.wave){key={3,p.first,0};found=true;break;}
    if(!found)throw std::runtime_error("HYPER_snapshot_wave_identity");
   }
   ar.Pod(key);
   if(!ar.Saving()){
    if(key[0]==0){
     if(key[1]<314||key[1]>346)throw std::runtime_error("HYPER_snapshot_bank");
     auto b=bank(key[1]);if(key[2]>=b->waves.size()||!b->waves[key[2]])throw std::runtime_error("HYPER_snapshot_wave");
     v.wave=b->waves[key[2]];
    }else if(key[0]==1){
     if(key[1]>65535||key[2])throw std::runtime_error("HYPER_snapshot_music");
     auto found=music.find(key[1]);
     if(found==music.end()){
      char name[32];std::snprintf(name,sizeof(name),"Y_%04u.adx",key[1]);
      if(stream_load){auto source=stream_load(name);Bytes head(std::min(size_t(64),source->size()));source->read(0,head.data(),head.size());music[key[1]]=adx(std::move(head),source);}
      else music[key[1]]=adx(load(name));
     }
     v.wave=music.at(key[1]);
    }else if(key[0]==2){
     if(key[2]||key[1]>=be32(announcer_data,4))throw std::runtime_error("HYPER_snapshot_announcer");
     auto found=announcers.find(key[1]);
     if(found==announcers.end()){
      auto off=be32(announcer_data,8+key[1]*8),size=be32(announcer_data,12+key[1]*8);
      if(uint64_t(off)+size>announcer_data.size())throw std::runtime_error("HYPER_snapshot_announcer_size");
      announcers[key[1]]=adx(Bytes(announcer_data.begin()+off,announcer_data.begin()+off+size));
     }
     v.wave=announcers.at(key[1]);
    }else if(key[0]==3){
     auto cue=maxVoices.find(key[1]);
     if(key[2]||cue==maxVoices.end())throw std::runtime_error("HYPER_snapshot_max_voice");
     v.wave=cue->second.wave;
    }else throw std::runtime_error("HYPER_snapshot_wave_kind");
   }
   ar.Pod(v.position);ar.Pod(v.volume);ar.Pod(v.pan);ar.Pod(v.role);ar.Pod(v.channel);
   uint8_t loop=v.loop,saved=v.stream.saved,stop=v.stop_after_fade;
   ar.Pod(loop);ar.Pod(v.stream.h1);ar.Pod(v.stream.h2);ar.Pod(v.stream.loop1);ar.Pod(v.stream.loop2);
   ar.Pod(v.stream.block);ar.Pod(v.stream.pcm);ar.Pod(saved);
   ar.Pod(v.envelope.a);ar.Pod(v.envelope.b);ar.Pod(v.envelope.phase);ar.Pod(v.envelope.counter);
   ar.Pod(v.envelope.clock);ar.Pod(v.envelope.level);
   ar.Pod(v.gain);ar.Pod(v.fade_start);ar.Pod(v.fade_target);ar.Pod(v.fade);ar.Pod(v.fade_total);ar.Pod(stop);
   ar.Check(loop<=1&&saved<=1&&stop<=1&&v.volume<=255&&v.pan<=255&&v.role>=0&&v.role<=2&&
            v.channel>=-1&&v.channel<=127&&v.envelope.phase<=4&&v.envelope.level>=0&&v.envelope.level<=32767&&
            v.gain<=65535&&v.fade_start<=65535&&v.fade_target<=65535&&v.fade<=v.fade_total&&v.stream.block>=-1);
   if(!ar.Ok())return;
   if(!ar.Saving()){v.loop=loop;v.stream.saved=saved;v.stop_after_fade=stop;voices.push_back(std::move(v));}
  }
 }
 // Decoder validation entry points use original compressed data as fixtures.
 static std::vector<int16_t> decode_adx(const Bytes& b){auto w=adx(b);Stream s;std::vector<int16_t> out(w->samples*w->channels);for(unsigned i=0;i<w->samples;++i){auto* p=streamed(*w,s,i);for(unsigned c=0;c<w->channels;++c)out[i*w->channels+c]=p[c];}return out;}
 static std::vector<int16_t> decode_vag(const Bytes& b,unsigned rate){return vag(b,0,b.size(),rate,false)->pcm;}
};

} // namespace alpha::hyper_backend
