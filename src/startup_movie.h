#pragma once
#include <SDL3/SDL.h>
#include <filesystem>
#include <memory>
namespace alpha {
class StartupMovie {
    struct Impl;
    std::unique_ptr<Impl> impl_;
    StartupMovie();
public:
    StartupMovie(const StartupMovie&)=delete;
    StartupMovie& operator=(const StartupMovie&)=delete;
    ~StartupMovie();
    static std::unique_ptr<StartupMovie> open(SDL_Renderer*,const std::filesystem::path&);
    bool tick();
};
}
