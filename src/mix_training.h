#pragma once

#include "native_game.h"

namespace alpha::mix_training {

// CPS2Turbo v0.32. The selector activates both player slots through the
// original Start input. These fields are accessed only by local Training.
inline constexpr uint16_t start = 0x400;
inline constexpr uint32_t clock = 0xff8109;
inline constexpr uint32_t clockFields = 0xff810a;
inline constexpr uint16_t fullHealth = 0xa0;
inline constexpr std::array<uint32_t, 2> player{0xff8400, 0xff8800};
inline constexpr uint32_t health = 0x50;
inline constexpr uint32_t positionX = 0x10;

enum class Dummy { Idle, Guard, CrouchGuard, Player2 };
inline constexpr std::array dummyNames{"IDLE", "GUARD", "CROUCH GUARD", "PLAYER 2"};

inline bool selecting(cps2recomp::Machine& board) {
    return board.Read16(0xff8000) == 2 && board.Read16(0xff8004) == 2;
}

inline bool fighting(cps2recomp::Machine& board) {
    return board.Read16(0xff8000) == 2 && board.Read16(0xff8004) == 4 &&
           board.Read16(0xff8008) == 6 && board.Read16(0xff800c) == 6 &&
           board.Read8(0xff80ac) == 3;
}

inline rhk::net::Pads prepare(cps2recomp::Machine& board, rhk::net::Pads pads, Dummy dummy) {
    if (board.Read16(0xff8000) == 0x10) {
        const uint16_t pressed = board.frame % 16 < 4 ? start : 0;
        return {pressed, pressed};
    }
    if (selecting(board) && (pads.p1 & start)) {
        return {0, pads.p2 | (pads.p1 & (start - 1))};
    }
    if (!fighting(board)) return pads;

    board.Write8(clock, 99);
    board.Write8(clockFields, 60);
    for (const auto address : player)
        board.Write16(address + health, fullHealth);
    if (dummy == Dummy::Player2) return pads;
    pads.p2 = 0;
    if (dummy != Dummy::Idle) {
        const bool right = board.Read16(player[1] + positionX) >= board.Read16(player[0] + positionX);
        pads.p2 = right ? cps2recomp::kRight : cps2recomp::kLeft;
        if (dummy == Dummy::CrouchGuard) pads.p2 |= cps2recomp::kDown;
    }
    return pads;
}
}
