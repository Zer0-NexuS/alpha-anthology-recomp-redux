#pragma once
#include <SDL3/SDL.h>
#include <array>
#include <cstdint>
#include <span>
#include <vector>

namespace alpha::native_options {

struct OriginalMenuAudioState {
    std::array<uint32_t,3> positions{},gains{};
    uint64_t remainder=0;
    bool operator==(const OriginalMenuAudioState&)const=default;
};

class OriginalMenuAudio {
    struct Voice {
        std::vector<int16_t> samples;
        unsigned position = 0;
        unsigned gain = 0;
    };
    std::array<Voice, 3> voices;
    SDL_AudioStream* stream = nullptr;
    uint64_t remainder = 0;
public:
    explicit OriginalMenuAudio(std::span<const uint8_t>);
    ~OriginalMenuAudio();
    OriginalMenuAudio(const OriginalMenuAudio&) = delete;
    OriginalMenuAudio& operator=(const OriginalMenuAudio&) = delete;
    void trigger(uint32_t originalService);
    void tick(unsigned hostVolume, unsigned originalVolume);
    OriginalMenuAudioState state()const;
    bool validState(const OriginalMenuAudioState&)const;
    void restoreState(const OriginalMenuAudioState&);
    void reset();
};

}
