#pragma once
#include "../naomi/session.h"
#include <functional>
namespace alpha::dreamcast {
using HostCallbacks=alpha::naomi::HostCallbacks;
struct Game {std::filesystem::path disc;std::vector<std::uint8_t> boot;};
Game load_game(const std::filesystem::path&,const std::function<void(unsigned)>& progress={});
void run_game(const Game&,const std::filesystem::path& platform_save,const HostCallbacks&);
}
