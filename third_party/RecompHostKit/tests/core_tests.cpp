#ifdef NDEBUG
#undef NDEBUG
#endif
#include "recomp_hostkit/rollback.hpp"
#include "recomp_hostkit/messages.hpp"
#include "recomp_hostkit/clock.hpp"
#include "arena.hpp"
#include <algorithm>
#include <cassert>
#include <iostream>
#include <random>
using namespace rhk;using namespace rhk::net;
Pad input(unsigned slot,u64 frame){return frame%83<41?Pad(1u<<((frame/41+slot)%2)):0;}
int main(){
 const auto id=random_id();const auto key=random_key();const auto game=demo::identity();Ephemeral c,s;auto hello=make_hello(id,key,c,Role::Player,game,random_id());Hello hh;assert(read_hello(hello.view(),id,key,hh));
 auto welcome=make_welcome(id,key,s,Role::Player,game,{2,8},random_id(),hello.view());Welcome wh;assert(read_welcome(welcome.view(),id,key,hello.view(),wh));ChannelKeys client,server;assert(derive_keys(false,c,s.pub,key,hello.view(),welcome.view(),client));assert(derive_keys(true,s,c.pub,key,hello.view(),welcome.view(),server));assert(client.rx==server.tx&&client.tx==server.rx);
 Channel tx(client),rx(server);Message m;m.kind=MessageKind::Inputs;m.match=5;m.base=2;m.count=16;for(unsigned i=0;i<16;++i)m.input[i]=(Pad(1)<<63)|i;auto plain=encode(m),encrypted=tx.seal(plain.view());Packet decoded;auto damaged=encrypted;damaged.bytes[40]^=1;assert(!rx.open(damaged.view(),decoded));assert(rx.open(encrypted.view(),decoded));Message parsed;assert(decode(decoded.view(),parsed)&&parsed.input==m.input);assert(!rx.open(encrypted.view(),decoded));assert(!read_hello(hello.view(),id,random_key(),hh));
 auto bad=welcome;bad.bytes[90]^=1;assert(!read_welcome(bad.view(),id,key,hello.view(),wh));assert(!client_may_send(Role::Spectator,MessageKind::Inputs));assert(!server_may_send(Role::Spectator,MessageKind::Inputs));
 std::mt19937 random(17);for(unsigned trial=0;trial<50000;++trial){Packet p;p.size=random()%513;for(std::size_t i=0;i<p.size;++i)p.bytes[i]=u8(random());Message x;(void)decode(p.view(),x);Header h;(void)read_header(p.view(),h);}
 std::cout<<"PASS encrypted exchange, tamper/replay/role rejection and50000 malformed packets\n";
 Machine a(std::make_unique<demo::Arena>(),123),b(std::make_unique<demo::Arena>(),123),reference(std::make_unique<demo::Arena>(),123);
 Rollback ra(a,0,2,8),rb(b,1,2,8);constexpr u64 total=2000;
 struct Delivery{unsigned at,to;u64 frame;Pad pad;};std::vector<Delivery> pending;u64 sent[2]{2,2},committed[2]{};u64 samples[2]{},effects[2]{};
 for(unsigned time=0;time<20000&&(ra.committed()<total||rb.committed()<total);++time){
  std::shuffle(pending.begin(),pending.end(),random);
  for(std::size_t i=0;i<pending.size();){auto d=pending[i];if(d.at>time){++i;continue;}assert((d.to?rb:ra).receive_input(d.frame,d.pad));pending.erase(pending.begin()+i);}
  assert(ra.acknowledge(rb.remote_received())&&rb.acknowledge(ra.remote_received()));
  for(unsigned slot=0;slot<2;++slot){auto& r=slot?rb:ra;if(r.frame()<total)r.advance(input(slot,r.frame()+2));for(;sent[slot]<r.local_ready();++sent[slot]){Pad p;assert(r.local_input(sent[slot],p));unsigned when=time+1+random()%7;pending.push_back({when,1-slot,sent[slot],p});if(sent[slot]%13==0)pending.push_back({when+1,1-slot,sent[slot],p});}}
  for(unsigned slot=0;slot<2;++slot)(slot?rb:ra).commit([&](u64 f,Pads p,std::span<const std::int16_t> pcm,std::span<const Effect> fx,const Digest*){assert(f==committed[slot]++);assert(p==(f<2?Pads{}:Pads{input(0,f),input(1,f)}));samples[slot]+=pcm.size();effects[slot]+=fx.size();});
 }
 for(u64 f=0;f<total;++f)reference.step(f<2?0:input(0,f),f<2?0:input(1,f));
 assert(ra.committed()==total&&rb.committed()==total&&a.digest()==b.digest()&&a.digest()==reference.digest());assert(samples[0]==total*1600&&samples[0]==samples[1]&&effects[0]==effects[1]);assert(ra.rollbacks()&&rb.rollbacks());assert(!ra.receive_input(max_frame,0));assert(!ra.acknowledge(max_frame));
 std::cout<<"PASS2000 deterministic frames under delay/duplication/reordering, rollback="<<ra.rollbacks()+rb.rollbacks()<<", audio/effects emitted once\n";
 TickRate arcade{1149,20};assert(arcade.time_ns(1149)==20000000000ull&&arcade.frame_at(20000000000ull)==1149);assert((TickRate{60,1}.frame_at(1000000000ull)==60));u64 epoch=0;assert(deadline(arcade,1000000000ull,epoch,0).stalled);
 std::cout<<"PASS rational57.45/60Hz clocks and bounded stall handling\n";
}
