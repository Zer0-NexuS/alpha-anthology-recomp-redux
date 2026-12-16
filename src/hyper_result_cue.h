#pragma once
#include <cstdint>

namespace alpha {
// The native VS route announces a winner even when that actor is the COM.
// Resolve its outcome cue from the sole human's perspective at a settled result.
// Keep previews, draws, two-human play and other scene commands unchanged.
template<class Board> uint16_t hyperResultCue(uint16_t cue,Board& board) {
    if((cue!=0x112&&cue!=0x113)||board.Read16(0xff8000)!=2||
       board.Read16(0xff8004)!=4||board.Read16(0xff8008)!=6||
       board.Read16(0xff800c)<8||board.Read8(0xff4201)!=1)return cue;
    const bool com0=board.Read8(0xff4311)==1,com1=board.Read8(0xff4310)==1;
    if(com0==com1)return cue;
    const unsigned human=com0?1:0;
    const int life=int16_t(board.Read16(0xff8450+human*0x400));
    const int opponent=int16_t(board.Read16(0xff8450+(1-human)*0x400));
    // All native VS life bars start at 144. A settled result can also be
    // a timeout with both actors alive; ties retain the original cue.
    if(life<opponent&&opponent>0)return 0x113;
    if(life>opponent&&life>0)return 0x112;
    return cue;
}
}
