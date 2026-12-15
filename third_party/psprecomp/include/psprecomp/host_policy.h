#ifndef PSPRECOMP_HOST_POLICY_H
#define PSPRECOMP_HOST_POLICY_H
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
/* Set before starting guest threads, clear after joining them. The ordered
 * guest register file remains serialized by the original scheduler baton. */
void psp_threadman_set_host_enter(void (*enter)(void *), void *context);
/* Configure before scheduler initialization. Fractional microseconds carry
 * between frame waits; long sessions do not accumulate truncated periods. */
int psp_threadman_set_frame_rate(unsigned numerator, unsigned denominator);
/* A native wait at a completed-frame boundary. Save the caller's register
 * context and let other guest carriers run until the callback returns.
 * The callback must not access guest state or throw through this C function.
 * The host owns cancellation of its wait. On return CPU ownership and the
 * complete register context are restored before guest execution resumes. */
void psp_threadman_host_wait(void (*wait)(void *), void *context);
/* Audio shares the player's paused monotonic timeline. Without an installed
 * player clock it retains wall-clock pacing for developer/legacy hosts. */
uint64_t psp_threadman_audio_clock_us(void);
#ifdef __cplusplus
}
#endif
#endif
