#pragma once
#include "original_menu_audio.h"

namespace alpha::native_options {
// Local file-only state. Network snapshots never contain host audio devices,
// physical input state or presentation preferences.
struct OriginalAppState {
    std::vector<uint8_t> saveImage,menu;
    std::array<uint16_t,2> held{};
    std::array<uint32_t,2> repeat{};
    std::array<uint8_t,2> rapid{};
    uint64_t lastP1=0,lastP2=0;
    bool exitQueued=false,blockActions=false,recordsInstalled=false;
    std::vector<std::array<uint8_t,16>> soundRequests;
    OriginalMenuAudioState audio;
};
std::vector<uint8_t> encodeOriginalAppState(const OriginalAppState&);
OriginalAppState decodeOriginalAppState(std::span<const uint8_t>);
}
