#pragma once
#include "recomp_hostkit/game.hpp"
namespace rhk::demo {
struct ArenaState {
 net::u64 tick=0,rng=1;std::int32_t x=320<<16,y=180<<16,vx=3<<16,vy=1<<16;
 std::array<std::int32_t,2> paddles{180,180};std::array<net::u32,2> scores{};
 net::u32 serve=60,beep=0,phase=0;
 bool operator==(const ArenaState&)const=default;
};
class Arena final:public net::Game {
 ArenaState s;
 net::u64 random();void serve();
public:
 void reset(net::u64 seed)override;
 net::Bytes save()const override;void load(std::span<const net::u8>)override;
 net::Output step(net::Pads)override;
 const ArenaState& state()const{return s;}
};
net::Digest identity();
}
