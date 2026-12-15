#pragma once
#include "../third_party/cps2recomp/machine/machine.h"
#include <array>
#include <random>

namespace alpha {

inline void applyHyperMaxComSelection(cps2recomp::Machine &board, uint32_t grid, uint32_t versions) {
    constexpr uint32_t selection = 0xFF8000;
    constexpr uint32_t versusMode = 0xFF4201;
    if (board.Read16(selection) != 2 || board.Read16(selection + 4) != 2 ||
        board.Read8(versusMode) != 1) return;
    const auto screen = board.Read16(selection + 8);
    if (screen != 4 && screen != 10) return;

    const bool firstCom = board.Read8(0xFF4311) == 1;
    const bool secondCom = board.Read8(0xFF4310) == 1;
    if (firstCom == secondCom) return;

    const uint32_t human = firstCom ? 0xFF8800 : 0xFF8400;
    const uint32_t computer = firstCom ? 0xFF8400 : 0xFF8800;
    auto &pad = board.players[firstCom ? 0 : 1];
    pad = 0;
    if (screen == 10) {
        // Confirm the CPU's default handicap with the human's own confirmation.
        pad = board.players[firstCom ? 1 : 0] & (cps2recomp::kPunch1 | cps2recomp::kPunch2 |
               cps2recomp::kPunch3 | cps2recomp::kKick1 | cps2recomp::kKick2 | cps2recomp::kKick3);
        return;
    }

    // Let the human choose a character and let the board see a released
    // button between the CPU's confirmations of the native selection steps.
    if (board.Read8(human + 5) == 0 || board.frame % 2 != 0) return;
    const auto step = board.Read8(computer + 5);
    if (step >= 12 || board.Read8(computer + 4) != 2) return;

    if (step == 0) {
        std::array<uint8_t, 64> valid{};
        unsigned count = 0;
        for (unsigned cell = 0; cell < valid.size(); ++cell) {
            // The translated PS2 grid uses the byte lane opposite the 68K.
            const auto id = board.Read8((grid + cell) ^ 1);
            if (id < 0x28 || id == 0x2D || id == 0x2E) valid[count++] = cell;
        }
        if (count == 0) return;
        // Derive the draw from the original match RNG and frame counter.
        // Both are already saved by the board and survive rollback.
        std::seed_seq seed{uint32_t(board.frame), uint32_t(board.Read16(0xFF80AE)), uint32_t(computer)};
        std::minstd_rand draw(seed);
        const unsigned cell = valid[std::uniform_int_distribution<unsigned>(0, count - 1)(draw)];
        const auto fighter = board.Read8((grid + cell) ^ 1);
        board.Write16(computer + 0x12, cell % 8);
        board.Write16(computer + 0x16, cell / 8);
        // The cached ID is the same one used to validate a human cursor.
        board.Write8(computer + 0x103, fighter);
        board.Write8(computer + 0x117, fighter);
    } else if (step == 2) {
        const auto base = board.Read8(computer + 0x117);
        for (unsigned version = 0; version < 4; ++version) {
            if (board.Read8((versions + 4 * base + version) ^ 1) != base) continue;
            board.Write8(computer + 0x5C, version);
            board.Write8(computer + 0x103, base);
            break;
        }
    }
    pad = cps2recomp::kPunch1;
}

}
