#pragma once
#include <cstdint>
namespace alpha {
inline constexpr std::uint64_t gameRateNumerator=59637405;
inline constexpr std::uint64_t gameRateDenominator=1000000;
inline constexpr double gameRateHz=59.637405;
/* Integer deadlines preserve the fractional nanoseconds instead of adding a
 * truncated frame duration repeatedly. Products remain bounded for sessions
 * much longer than a practical steady_clock epoch. */
inline constexpr std::uint64_t gameTimeNs(std::uint64_t frames){
 constexpr std::uint64_t numerator=1000000000000000ULL;
 constexpr auto whole=numerator/gameRateNumerator,remainder=numerator%gameRateNumerator;
 return frames*whole+(frames/gameRateNumerator)*remainder+((frames%gameRateNumerator)*remainder)/gameRateNumerator;
}
static_assert(gameTimeNs(gameRateNumerator)==1000000000000000ULL);
static_assert(gameTimeNs(1)==16767999);
}
