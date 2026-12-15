#pragma once
#include "draw_packet.h"
#include "language.h"
#include <filesystem>
#include <functional>
#include <span>

namespace alpha::naomi {
struct HostCallbacks {
    std::function<std::vector<std::uint32_t>(DrawPacket)> render;
    std::function<std::uint32_t(unsigned)> input;
    std::function<void(std::uint64_t)> vblank;
    std::function<void(std::span<const std::int16_t>)> audio;
    std::function<bool()> stopping;
    // Optional read-only checkpoint observer for private trace/acceptance tools.
    std::function<void(std::uint64_t,std::span<const std::uint8_t>)> inspect;
    bool native_dispatch=true; // Private equivalence tools may select the old native dispatcher.
    std::function<std::array<std::filesystem::path,2>()> vmu_cards;
    Language language=Language::Japanese;
};
std::vector<std::uint8_t> load_game(const std::filesystem::path&);
void run_game(std::span<const std::uint8_t>,const std::filesystem::path& save,const HostCallbacks&);
}
