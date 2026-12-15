#pragma once

#include "native_game.h"

namespace alpha::gemfighter {

inline constexpr int wing = cps2recomp::Video::kWideSide;
inline constexpr uint32_t cameraLeft = 0xff82c4;
inline constexpr uint32_t cameraRight = 0xff82c6;

inline uint16_t WorkWord(const cps2recomp::Machine &machine, uint32_t address) {
    const auto offset = address & 0xffff;
    return uint16_t(machine.ram[offset] << 8) | machine.ram[offset + 1];
}

inline bool Round(const cps2recomp::Machine &machine) {
    const auto mode = WorkWord(machine, 0xff8000);
    if (mode == 2)
        return WorkWord(machine, 0xff8004) == 4 && WorkWord(machine, 0xff8008) == 4;
    return mode == 0x20 || mode == 0x3e; // Attract fights.
}

inline bool StageLoaded(const cps2recomp::Machine &machine) {
    return machine.ram[0x8281] != 0 &&
        WorkWord(machine, cameraRight) >= WorkWord(machine, cameraLeft) + 2 * wing;
}

// Used by the original recovered camera, throw walls and scene-object culler.
// Keeping the operands in those routines preserves the original flags, timing and vertical movement.
inline unsigned BattleMargin(const cps2recomp::M68K &cpu) {
    auto *game = static_cast<const NativeGame *>(cpu.ownContext);
    if (!game || !game->wideGameplay()) return 0;
    auto &machine = game->machine();
    return Round(machine) && StageLoaded(machine) ? wing : 0;
}

} // namespace alpha::gemfighter
