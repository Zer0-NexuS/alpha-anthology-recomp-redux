#pragma once
#include "game.hpp"
#include <algorithm>
#include <limits>
#include <stdexcept>
namespace rhk {
struct TickRate {
 net::u32 numerator=60,denominator=1;
 constexpr void validate() const {
  if (!numerator || !denominator || net::u64(numerator) > 1000ull * denominator)
   throw std::invalid_argument("Tick rate must be positive and at most 1000 Hz");
 }
 constexpr net::u64 time_ns(net::u64 frame) const {
  validate();
  const auto ns = static_cast<unsigned __int128>(frame) * 1000000000ull * denominator / numerator;
  if (ns > std::numeric_limits<net::u64>::max()) throw std::overflow_error("Clock range exceeded");
  return static_cast<net::u64>(ns);
 }
 constexpr net::u64 frame_at(net::u64 ns) const {
  validate();
  return static_cast<net::u64>(static_cast<unsigned __int128>(ns) * numerator /
                               (1000000000ull * denominator));
 }
};
struct Deadline{net::u64 target;bool stalled;};
inline Deadline deadline(TickRate rate,net::u64 now,net::u64& epoch,net::u64 frame,unsigned max_catchup=8){
 auto target=rate.frame_at(now>=epoch?now-epoch:0);if(target>frame&&target-frame>max_catchup){const auto t=rate.time_ns(frame);epoch=now>=t?now-t:0;return {frame,true};}return {target,false};
}
}
