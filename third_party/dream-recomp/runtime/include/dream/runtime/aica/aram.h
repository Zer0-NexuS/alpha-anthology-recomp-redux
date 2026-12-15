// AICA sound RAM geometry. Dreamcast has 2 MiB; NAOMI has 8 MiB.
#pragma once
#include <cstdint>
#include <stdexcept>

namespace dream::aica {
inline std::uint32_t sound_ram_mask(std::uint32_t bytes) {
    if (bytes != 0x200000u && bytes != 0x800000u)
        throw std::invalid_argument("AICA requires a 2 MiB or 8 MiB sound RAM profile");
    return bytes - 1u;
}
}
