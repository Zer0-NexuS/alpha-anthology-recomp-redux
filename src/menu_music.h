#pragma once

#include <filesystem>
#include <memory>

namespace alpha {
class MenuMusic {
    struct Playback;
    std::filesystem::path path;
    std::unique_ptr<Playback> playback;
    bool attempted=false;
public:
    explicit MenuMusic(std::filesystem::path file);
    ~MenuMusic();
    void update(bool inCollectionMenu,unsigned volume);
};
}
