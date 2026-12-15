#ifndef ALPHA_MAX_TIMING_H
#define ALPHA_MAX_TIMING_H
#include <stdint.h>
#define ALPHA_MAX_RATE_NUMERATOR 59637405u
#define ALPHA_MAX_RATE_DENOMINATOR 1000000u
/* Exact phase of the requested native PC timing, retaining the original
 * 286-interval horizontal-counter ABI. Host and virtual deadlines agree. */
static inline uint32_t alpha_max_hcount(uint64_t microseconds){
    const uint64_t divisor=1000000ull*ALPHA_MAX_RATE_DENOMINATOR;
    const uint64_t phase=(uint64_t)(((unsigned __int128)microseconds*ALPHA_MAX_RATE_NUMERATOR)%divisor);
    return (uint32_t)(phase*286u/divisor);
}
#endif
