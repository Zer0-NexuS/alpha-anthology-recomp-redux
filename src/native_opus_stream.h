#pragma once
#include "../third_party/hyper_checkpoint_reference/windows_port/native_stream.hpp"
#include <cstdint>
#include <filesystem>

namespace alpha {
// Original timing remains in the ADX header; compact music supplies stereo
// PCM at those same frame positions without changing the game's audio clock.
class MusicPcmStream : public NativeAudioStream {
public:
    virtual const int16_t *pcmFrame(size_t frame)=0;
};
std::shared_ptr<NativeAudioStream> OpenHyperMusic(const std::filesystem::path &original);
}
