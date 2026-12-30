#pragma once

#include <algorithm>
#include <array>
#include <cstdint>

namespace alpha::battle_hud_bank {

enum class Edition { Alpha3, Upper, Hyper };

// Original native resource-map slot 1 (plan2.bin) contains the HUD artwork.
// Alpha3's recovered atlas deduplicates 59 sparse cells with fighter banks.
// These are not unique portraits. The HUD's genuine low-palette portrait
// region is separate. A shared actor cell must not gain panel ownership by
// being airborne at a corner. Palette-driven notices and gauges are not
// classified by this predicate.
inline constexpr std::array<uint32_t,59> arcadeSharedActorCells{
    0x16c80u, 0x16c81u, 0x16c82u, 0x16c84u, 0x16c85u, 0x16c86u, 0x16c87u, 0x16c88u,
    0x16c8bu, 0x16c8cu, 0x16c8du, 0x16e90u, 0x16fe0u, 0x16fe2u, 0x16fe9u, 0x16feeu,
    0x16ff2u, 0x16ff5u, 0x16ffbu, 0x16ffeu, 0x1780eu, 0x17973u, 0x17e19u, 0x18404u,
    0x18445u, 0x18499u, 0x1866bu, 0x186dau, 0x18affu, 0x19f28u, 0x1a042u, 0x1a043u,
    0x1a4f6u, 0x1a957u, 0x1aaa2u, 0x1ae3du, 0x1b648u, 0x1b90au, 0x1b993u, 0x1beabu,
    0x1bf09u, 0x1bff6u, 0x1c2b5u, 0x1c38du, 0x1c47eu, 0x1c4bau, 0x1c4dbu, 0x1c4ebu,
    0x1c4ecu, 0x1c530u, 0x1c55bu, 0x1c693u, 0x1c6dbu, 0x1ca17u, 0x1cb23u, 0x1d194u,
    0x1d2a1u, 0x1d33eu, 0x1da04u,
};

constexpr bool portraitPositionEligible(Edition edition,uint32_t tile) {
    switch(edition) {
    case Edition::Alpha3:
        return tile>=0x16c00u && tile<0x1e000u &&
            !std::binary_search(arcadeSharedActorCells.begin(),arcadeSharedActorCells.end(),tile);
    case Edition::Upper:
        return tile>=0x68000u && tile<0x72600u;
    case Edition::Hyper:
        return tile>=0x68000u && tile<0x6db00u;
    }
    return false;
}

} // namespace alpha::battle_hud_bank
