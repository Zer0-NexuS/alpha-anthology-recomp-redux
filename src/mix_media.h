#pragma once
#include <array>
#include <cstdint>
#include <filesystem>

namespace alpha {
inline constexpr char mixVersionLabel[] = "MIX v0.32";
struct MixRom { const char *name; uint64_t bytes; const char *digest; };
inline constexpr std::array mixRoms{
#define MIX_ROM(name, bytes, digest) MixRom{name,bytes,digest},
#include "mix_media.inc"
#undef MIX_ROM
};
inline bool MixMediaPresent(const std::filesystem::path &folder) {
#ifdef ALPHA_COLLECTION_SFZ3MIX
    for (const auto &file:mixRoms) {
        std::error_code error;
        if (std::filesystem::file_size(folder/file.name,error)!=file.bytes || error) return false;
    }
    return true;
#else
    (void)folder;
    return false;
#endif
}
}
