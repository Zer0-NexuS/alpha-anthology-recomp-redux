#pragma once
#include <cstdint>
namespace alpha::naomi {
// NAOMI's requested 60 Hz presentation is independent of the CPS/Saturn/MAX
// collection rate. Keep the hardware CPU and 44.1 kHz audio clocks unchanged.
inline constexpr std::uint64_t rateNumerator=60,rateDenominator=1;
inline constexpr std::uint64_t frameTimeNs(std::uint64_t frames){return frames/60*1000000000ull+(frames%60)*1000000000ull/60;}
static_assert(frameTimeNs(60)==1000000000ull);
static_assert(frameTimeNs(1)==16666666ull);
}
