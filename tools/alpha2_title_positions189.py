"""Restore the original Alpha 2 title animation before naming native symbols."""
import re
import struct

from verified_module import load_module


# Each site pairs the recovered instruction and the original PS2 store.
SITES = {
    "alpha2": ("alpha2", 543, ((0x65096, 0x291184), (0x651E6, 0x291884), (0x6532E, 0x292044))),
    "gold": ("ro6", 526, ((0x3C8AE, 0x1691E4), (0x3C9FC, 0x169834), (0x3CB44, 0x169EE4))),
    "zero2alpha": ("zero2alpha", 348, ((0x3C6F2, 0x19CB54), (0x3C842, 0x19D254), (0x3C98A, 0x19DA14))),
}


# The PS2's video RAM starts at 0x820000, while the board renderer maps
# it at 0x900000. The title constructs palette pointers from these words.
TITLE_PALETTES = {
    "alpha2": ((0xA15C, 0x5D0A8), (0xA162, 0x5D0BC), (0xA16E, 0x5D0F8), 0x5D138),
    "gold": ((0x8656, 0x298F8), (0x865C, 0x2990C), (0x8668, 0x29948), 0x29988),
    "zero2alpha": ((0x88AE, 0x51A28), (0x88B4, 0x51A3C), (0x88C0, 0x51A78), 0x51AB8),
}


def title_constants(game, source_directory):
    if game not in SITES:
        return {}
    source, module_index, sites = SITES[game]
    if source_directory != source:
        return {}
    _, module = load_module(module_index)
    positions = {}
    for instruction, store in sites:
        load_y, load_base, load_actor, write_y = struct.unpack_from("<4I", module, store - 12)
        if (load_y, load_base, load_actor, write_y) != (
            0x3C030080, 0x3C027000, 0x8C421118, 0xAC430014
        ):
            raise ValueError(f"Original {game} opening logo store differs at {store:X}")
        positions[instruction] = (0xFF, load_y & 0xFFFF, "actor")
    *palette_sites, palette_store = TITLE_PALETTES[game]
    if struct.unpack_from("<I", module, palette_store)[0] != 0xAC43D540:
        raise ValueError(f"Original {game} title palette store differs at {palette_store:X}")
    for (instruction, store), page in zip(palette_sites, (0x82C0, 0x84A0, 0x8480)):
        if struct.unpack_from("<II", module, store-8) != (0x24030000|page, 0x3C027000):
            raise ValueError(f"Original {game} title palette selector differs at {store:X}")
        if struct.unpack_from("<I", module, store)[0] != 0xA4431124:
            raise ValueError(f"Original {game} title palette selector store differs at {store:X}")
        positions[instruction] = (page, page+0xE00, "palette")
    return positions


def restore_title_constants(text, positions, found):
    for address, (old, new, kind) in positions.items():
        if kind=="actor":
            trace = "move.l #$FF,0x14(a6)   2D7C 0000 00FF 0014"
        else:
            trace = f"move.w #${old:X},d0       303C {old:04X}"
        anchor = f"    // {address:06X}: {trace}\n"
        if anchor not in text:
            continue
        pattern = re.escape(anchor) + rf"( {{4}}\{{\n {{8}}const uint32_t value = )0x{old:X}u;"
        text, count = re.subn(pattern, lambda m: anchor + m[1] + f"0x{new:X}u;", text)
        if count != 1 or address in found:
            raise ValueError(f"Recovered opening logo store differs at {address:X}")
        found.add(address)
    return text
