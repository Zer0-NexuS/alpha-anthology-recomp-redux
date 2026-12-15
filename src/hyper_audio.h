#pragma once
#include <filesystem>
#include <memory>
#include <vector>
#include <span>
#include <cstdint>
namespace cps2recomp { class Machine; class Archive; }
namespace alpha {
// 48 kHz at the exact CPS2 clock, including when the audio files are absent.
constexpr uint64_t hyperAudioFramesAt(uint64_t frame) {
    return frame * (48000ull * 512 * 262) / 8000000;
}

class HyperAudio {
    struct Impl;
    std::unique_ptr<Impl> impl;
public:
    HyperAudio(cps2recomp::Machine&,const std::filesystem::path&,std::span<const uint8_t> maxVoices={});
    ~HyperAudio();
    void Command();
    void Frame(std::vector<int16_t>&);
    void Serialize(cps2recomp::Archive&);
};
}
