#ifdef NDEBUG
#undef NDEBUG
#endif
#include "recomp_hostkit/session.hpp"
#include "recomp_hostkit/json.hpp"
#include "arena.hpp"
#include <cassert>
#include <iostream>
#include <random>
using namespace rhk;using namespace rhk::net;
int main(){
 auto parses=[](std::string_view s){try{(void)parse_json(s);return true;}catch(const std::exception&){return false;}};
 assert(parses("{\"hello\":[1,true,false,null,\"ok\"]}"));for(auto s:{"{\"x\":1,\"x\":2}","[01]","[1e3]","[1.2]","[18446744073709551616]","[[[[[[[[[0]]]]]]]]]","{\"x\":\"\\u0100\"}","{\"x\":1}garbage"})assert(!parses(s));std::mt19937 rng(19);for(unsigned n=0;n<20000;++n){std::string x;for(unsigned i=0,count=rng()%256;i<count;++i)x+=char(rng()%128);(void)parses(x);}assert(valid_room_name("HOST TEST")&&!valid_room_name("<script>"));
 std::cout<<"PASS bounded JSON schema, duplicate/depth/number rejection and20000 malformed metadata strings\n";
 Factory factory=[](){return std::make_unique<demo::Arena>();};const auto game=demo::identity();Session host,guest,watch;
 host.host(factory,game,{2,8},0,"HOST KIT TEST");const auto port=host.info().port;assert(port>=1024);guest.join(factory,game,{0x7f000001,port},host.invitation(Role::Player),Role::Player);
 u64 time=0;auto poll=[&](){host.poll(time);guest.poll(time);watch.poll(time);time+=16;};
 for(unsigned i=0;i<200&&!host.info().player_connected;++i)poll();assert(host.info().player_connected&&guest.info().phase==Phase::Lobby);host.start_match();
 bool joined=false;constexpr u64 total=1200;
 for(unsigned i=0;i<10000;++i){
  poll();
  if(!joined&&host.info().frame>=100){watch.join(factory,game,{0x7f000001,port},host.invitation(Role::Spectator),Role::Spectator);joined=true;}
  if(host.info().frame<total)host.tick(host.info().frame%100<50?1:2);
  if(guest.info().frame<total)guest.tick(guest.info().frame%83<41?2:1);
  watch.catch_up();
  assert(host.info().phase!=Phase::Failed&&guest.info().phase!=Phase::Failed&&watch.info().phase!=Phase::Failed);
  if(joined&&host.info().confirmed==total&&guest.info().confirmed==total&&watch.info().frame==total)break;
 }
 assert(joined&&host.info().confirmed==total&&guest.info().confirmed==total&&watch.info().frame==total);for(unsigned i=0;i<30;++i)poll();assert(host.machine()->digest()==guest.machine()->digest()&&host.machine()->digest()==watch.machine()->digest());assert(host.info().spectators==1&&guest.info().spectators==1&&watch.info().spectators==1);
 std::cout<<"PASS real UDP host/player/late spectator,1200 confirmed frames, matching digests and spectator counts\n";
 host.end_match();for(unsigned i=0;i<30;++i)poll();assert(!host.machine()&&!guest.machine()&&!watch.machine());assert(guest.info().phase==Phase::Lobby&&watch.info().phase==Phase::Lobby);host.start_match();for(unsigned i=0;i<30;++i)poll();assert(host.machine()&&guest.machine()&&watch.machine());assert(host.machine()->digest()==guest.machine()->digest()&&host.machine()->digest()==watch.machine()->digest());
 watch.leave();for(unsigned i=0;i<30;++i)poll();assert(host.info().spectators==0&&guest.info().spectators==0);guest.leave();for(unsigned i=0;i<30;++i)poll();assert(!host.info().player_connected&&!host.machine());
 std::cout<<"PASS shared deterministic restart, spectator departure and player disconnect cleanup\n";
}
