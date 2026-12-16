#pragma once

#include <array>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <string>
#include <string_view>

namespace alpha::discs {
namespace fs = std::filesystem;

enum class Media : unsigned { PS2, PSP, Saturn, Dreamcast, Naomi, Changer, GBC, GBA, SNES };
enum class ImportMode { Prepare, Verify };

struct Source {
    std::string_view key, name, revision, filename, alternate, extensions;
};

inline constexpr std::array sources{
    Source{"ps2","Street Fighter Alpha Anthology (USA)","PS2 SLUS-21317","anthology-usa.iso","anthology-usa.chd","*.iso;*.chd"},
    Source{"psp","Street Fighter Alpha 3 MAX (USA)","PSP ULUS-10062 v1.00","alpha3-max-usa.iso","","*.iso"},
    Source{"saturn","Street Fighter Zero 3 (Japan)","Saturn T-1246G V1.002","zero3-saturn-japan.chd","","*.chd"},
    Source{"dreamcast","Street Fighter Zero 3 for Matching Service (Japan)","Dreamcast T1230M V1.002","zero3-matching-service-japan.chd","","*.chd"},
    Source{"naomi","Street Fighter Zero 3 Upper","NAOMI 180,355,072-byte extracted game image","sfz3ugd.bin","","*.bin"},
    Source{"changer","Street Fighter Zero / Alpha","Capcom Power System Changer","sfzch.zip","sfach.zip","*.zip"},
    Source{"gbc","Street Fighter Alpha: Warriors' Dreams","Game Boy Color 1 MiB verified dump","alpha.gbc","","*.gbc"},
    Source{"gba","Street Fighter Alpha 3","Game Boy Advance 8 MiB verified dump","alpha3.gba","","*.gba"},
    Source{"snes","Street Fighter Alpha 2","Super Nintendo 4 MiB verified dump","alpha2.sfc","","*.sfc"},
};

struct Game {
    std::string_view key, name;
    Media media;
};

inline constexpr std::array games{
    Game{"publicity","Alpha / Zero — Capcom Power System Changer",Media::Changer},
    Game{"alpha","Street Fighter Alpha",Media::PS2},
    Game{"alpha2","Street Fighter Alpha 2",Media::PS2},
    Game{"zero2alpha","Street Fighter Zero 2 Alpha",Media::PS2},
    Game{"alpha2gold","Street Fighter Alpha 2 Gold",Media::PS2},
    Game{"alpha3","Street Fighter Alpha 3",Media::PS2},
    Game{"upper","Street Fighter Alpha 3 Upper — Anthology",Media::PS2},
    Game{"upper-dreamcast","Zero 3 for Matching Service — Dreamcast",Media::Dreamcast},
    Game{"upper-naomi","Street Fighter Zero 3 Upper — NAOMI",Media::Naomi},
    Game{"max","Street Fighter Alpha 3 MAX — PSP",Media::PSP},
    Game{"hyper","HYPER Street Fighter Alpha",Media::PS2},
    Game{"hyper-max","HYPER Street Fighter Alpha MAX — Fan Edition",Media::PS2},
    Game{"gemfighter","Super Gem Fighter Mini Mix",Media::PS2},
    Game{"gbc-alpha","Street Fighter Alpha — Game Boy Color",Media::GBC},
    Game{"gba-alpha3","Street Fighter Alpha 3 — Game Boy Advance",Media::GBA},
    Game{"snes-alpha2","Street Fighter Alpha 2 — Super Nintendo",Media::SNES},
    Game{"saturn-zero3","Street Fighter Zero 3 — Sega Saturn",Media::Saturn},
};

inline const Source& profile(Media media) { return sources.at(static_cast<unsigned>(media)); }
inline bool cartridge(Media media) { return media == Media::GBC || media == Media::GBA || media == Media::SNES; }

using Progress = std::function<void(unsigned, std::string_view)>;

struct Imported {
    fs::path image;
    fs::path assets;
    std::string region;
    fs::path play_image;
};

fs::path named_image(const fs::path& root, Media media);
bool ps2_player_data_ready(const fs::path& data, std::string_view key);
Imported imported(const fs::path& root, Media media, ImportMode mode = ImportMode::Prepare);
Imported import_image(const fs::path& root, Media media, const fs::path& image, const Progress& progress,
                      ImportMode mode = ImportMode::Prepare);
Imported scan_media(const fs::path& root, Media media, const Progress& progress);
std::string utf8(const fs::path& path);
}
