#pragma once
#include "gpu_frame.h"
#include <memory>
#include <string>
#include <vector>
#include <functional>
#include <filesystem>
struct SDL_Renderer;
struct SDL_FRect;
namespace alpha::saturn {
/* Windows hardware Direct3D only. Construction rejects software adapters;
 * an unavailable GPU is an error, never a CPU rasterization fallback. */
class D3D11Video {
 struct Impl;std::unique_ptr<Impl> impl_;
public:
 using Progress=std::function<void(unsigned,const char*)>;
 explicit D3D11Video(SDL_Renderer*,Progress progress={});
 ~D3D11Video();
 D3D11Video(const D3D11Video&)=delete;
 void submit(GpuFrame&);
 void draw(const SDL_FRect&,unsigned filterFlags);
 std::vector<std::uint32_t> readback();
 void verifyPresentation();
 void verifyIntroPresentation();
    void enableProfiling();
 std::string deviceName()const;
 bool rasterIntro()const;
 std::uint64_t frameField()const;
 std::uint32_t sceneKey()const;
 std::string validationKey()const;
 void startupProgress(unsigned,const char*);
 void captureStartupFailure(const std::filesystem::path&)noexcept;
 void captureFrame(const std::filesystem::path&)noexcept;
};
}
