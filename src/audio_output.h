#pragma once
#include <cstdint>
#include <span>

namespace alpha {
// Host output preferences do not change deterministic game or sound-chip state.
void ProcessAudioOutput(std::span<int16_t> stereo,bool mono,unsigned volume);
}
