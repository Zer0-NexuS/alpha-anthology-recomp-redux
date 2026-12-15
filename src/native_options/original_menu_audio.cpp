#include "original_menu_audio.h"
#include <algorithm>
#include <bit>
#include <cstring>
#include <stdexcept>

namespace alpha::native_options {

OriginalMenuAudio::OriginalMenuAudio(std::span<const uint8_t> data) {
    if(data.empty())return;
    static_assert(std::endian::native == std::endian::little);
    std::array<uint32_t, 2> header;
    if (data.size() < 64 || std::memcmp(data.data(), "AANMSFX1", 8))
        throw std::runtime_error("Original menu sound resource is invalid");
    std::memcpy(header.data(), data.data() + 8, sizeof(header));
    if (header[0] != 22050 || header[1] != voices.size())
        throw std::runtime_error("Original menu sound format differs");
    for (unsigned index = 0; index < voices.size(); ++index) {
        std::array<uint32_t, 4> record;
        std::memcpy(record.data(), data.data() + 16 + index * sizeof(record), sizeof(record));
        if (record[0] != index + 2 || record[3] != 1 || record[1] > data.size()
            || uint64_t(record[2]) * 2 > data.size() - record[1])
            throw std::runtime_error("Original menu sound span differs");
        auto& voice = voices[index];
        voice.samples.resize(record[2]);
        std::memcpy(voice.samples.data(), data.data() + record[1], record[2] * 2);
        voice.position = voice.samples.size();
    }
    SDL_AudioSpec specification{SDL_AUDIO_S16, 2, 22050};
    stream = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &specification, nullptr, nullptr);
    if (stream) SDL_ResumeAudioStreamDevice(stream);
}

OriginalMenuAudio::~OriginalMenuAudio() { SDL_DestroyAudioStream(stream); }

OriginalMenuAudioState OriginalMenuAudio::state()const{
    OriginalMenuAudioState result;result.remainder=remainder;
    for(unsigned n=0;n<voices.size();++n){result.positions[n]=voices[n].position;result.gains[n]=voices[n].gain;}
    return result;
}
bool OriginalMenuAudio::validState(const OriginalMenuAudioState& value)const{
    if(value.remainder>=59637405)return false;
    for(unsigned n=0;n<voices.size();++n)if(value.positions[n]>voices[n].samples.size()||value.gains[n]>127)return false;
    return true;
}
void OriginalMenuAudio::restoreState(const OriginalMenuAudioState& value){
    if(!validState(value))throw std::runtime_error("Invalid original menu audio state");
    for(unsigned n=0;n<voices.size();++n){voices[n].position=value.positions[n];voices[n].gain=value.gains[n];}
    remainder=value.remainder;if(stream)SDL_ClearAudioStream(stream);
}
void OriginalMenuAudio::reset(){
    for(auto& voice:voices){voice.position=voice.samples.size();voice.gain=0;}
    remainder=0;if(stream)SDL_ClearAudioStream(stream);
}

void OriginalMenuAudio::trigger(uint32_t service) {
    unsigned index;
    switch (service) {
    case 0x14b3a0:
    case 0x14b3e0: index = 0; break;
    case 0x14b420: index = 1; break;
    case 0x14b460: index = 2; break;
    default: throw std::runtime_error("Original menu sound service differs");
    }
    voices[index].position = 0;
    voices[index].gain = index == 1 ? 80 : 40;
}

void OriginalMenuAudio::tick(unsigned hostVolume, unsigned originalVolume) {
    if (hostVolume > 100 || originalVolume > 127)
        throw std::runtime_error("Original menu sound volume is invalid");
    remainder += 22050ull * 1000000;
    const unsigned frames = remainder / 59637405;
    remainder %= 59637405;
    std::vector<int16_t> output(frames * 2);
    for (unsigned frame = 0; frame < frames; ++frame) {
        int mixed = 0;
        for (auto& voice : voices) {
            if (voice.position < voice.samples.size())
                mixed += int64_t(voice.samples[voice.position++]) * voice.gain * hostVolume * originalVolume
                       / (127 * 100 * 127);
        }
        const auto sample = int16_t(std::clamp(mixed, -32768, 32767));
        output[frame * 2] = sample;
        output[frame * 2 + 1] = sample;
    }
    if (stream && !SDL_PutAudioStreamData(stream, output.data(), output.size() * sizeof(int16_t)))
        throw std::runtime_error(SDL_GetError());
}

}
