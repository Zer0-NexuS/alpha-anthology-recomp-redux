#include "arena.hpp"
#include "build_id.hpp"
#include "recomp_hostkit/crypto.hpp"
#include <algorithm>
#include <cstring>
namespace rhk::demo {
using namespace net;
u64 Arena::random(){s.rng^=s.rng<<13;s.rng^=s.rng>>7;s.rng^=s.rng<<17;return s.rng;}
void Arena::serve(){s.x=320<<16;s.y=180<<16;s.vx=(random()&1)?3<<16:-(3<<16);const int y=int(random()%5)-2;s.vy=(y?y:1)*65536;s.serve=60;}
void Arena::reset(u64 seed){s={};s.rng=seed?seed:1;serve();}
Bytes Arena::save()const{
 Bytes out{'R','H','A','1'};auto put=[&](u64 n,unsigned size){for(unsigned i=0;i<size;++i)out.push_back(u8(n>>(8*i)));};
 put(s.tick,8);put(s.rng,8);for(auto n:{s.x,s.y,s.vx,s.vy,s.paddles[0],s.paddles[1]})put(u32(n),4);for(auto n:{s.scores[0],s.scores[1],s.serve,s.beep,s.phase})put(n,4);return out;
}
void Arena::load(std::span<const u8> bytes){
 if(bytes.size()!=64||std::memcmp(bytes.data(),"RHA1",4))throw std::runtime_error("Arena snapshot schema mismatch");
 std::size_t at=4;auto get=[&](unsigned n){u64 x=0;for(unsigned i=0;i<n;++i)x|=u64(bytes[at++])<<(8*i);return x;};ArenaState v;
 v.tick=get(8);v.rng=get(8);for(auto* p:{&v.x,&v.y,&v.vx,&v.vy,&v.paddles[0],&v.paddles[1]})*p=std::int32_t(u32(get(4)));
 for(auto* p:{&v.scores[0],&v.scores[1],&v.serve,&v.beep,&v.phase})*p=u32(get(4));
 if(!v.rng||v.tick>max_frame||v.paddles[0]<36||v.paddles[0]>324||v.paddles[1]<36||v.paddles[1]>324||v.x<-(16<<16)||v.x>656<<16||v.y<0||v.y>360<<16||v.vx<-(8<<16)||v.vx>8<<16||v.vy<-(8<<16)||v.vy>8<<16||v.serve>60||v.beep>2400||v.phase>255)throw std::runtime_error("Invalid arena snapshot");s=v;
}
Output Arena::step(Pads pads){
 Output output;const Pad values[]{pads.p1,pads.p2};for(unsigned i=0;i<2;++i)s.paddles[i]=std::clamp(s.paddles[i]+((values[i]&2)?4:0)-((values[i]&1)?4:0),36,324);
 auto hit=[&](int player){s.beep=1200;output.effects.push_back({1,player,120});};
 if(s.serve)--s.serve;else{
  const auto old=s.x;s.x+=s.vx;s.y+=s.vy;
  if(s.y<8<<16){s.y=(16<<16)-s.y;s.vy=-s.vy;hit(-1);}if(s.y>352<<16){s.y=(704<<16)-s.y;s.vy=-s.vy;hit(-1);}
  const int y=s.y/65536;
  if(s.vx<0&&old>32<<16&&s.x<=32<<16&&y>=s.paddles[0]-38&&y<=s.paddles[0]+38){s.x=32<<16;s.vx=-s.vx;s.vy=std::clamp((y-s.paddles[0])*4000,-3*65536,3*65536);hit(0);}
  if(s.vx>0&&old<608<<16&&s.x>=608<<16&&y>=s.paddles[1]-38&&y<=s.paddles[1]+38){s.x=608<<16;s.vx=-s.vx;s.vy=std::clamp((y-s.paddles[1])*4000,-3*65536,3*65536);hit(1);}
  if(s.x<-(8<<16)){++s.scores[1];serve();hit(1);}else if(s.x>648<<16){++s.scores[0];serve();hit(0);}
 }
 output.audio.resize(1600);
 for(unsigned i=0;i<800;++i){int sample=0;if(s.beep){--s.beep;s.phase=(s.phase+9)&255;sample=(int(s.phase<128?s.phase:255-s.phase)-64)*60;}output.audio[i*2]=output.audio[i*2+1]=std::int16_t(sample);}
 ++s.tick;return output;
}
Digest identity(){
 auto hash=[](std::string_view x){return hash32({reinterpret_cast<const u8*>(x.data()),x.size()});};
 return fingerprint({"rhk.rollback-arena","arena-state-1:64le","u64:up=bit0;down=bit1",detail::arena_id,hash("procedural no game files"),hash("2players;640x360;seededserve;60hz"),60,1});
}
}
