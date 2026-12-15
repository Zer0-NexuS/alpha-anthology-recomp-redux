#pragma once
#include "native_game.h"
#include <deque>

namespace alpha {
class SoundPreview {
    NativeGame player;
    rhk::net::Bytes prepared;
    cps2recomp::Z80::Mode mode;
    std::deque<std::array<uint8_t,16>> pending;
    bool active=false;
public:
    static unsigned count(const Assets &assets){return assets.gemfighter?0x7ED:assets.hyper?0x1200:assets.alpha1?0x300:assets.alpha2Audio()?0x400:0xAC0;}
    explicit SoundPreview(std::shared_ptr<const Assets>,cps2recomp::Z80::Mode=cps2recomp::Z80::Mode::Native);
    void play(unsigned sound);
    void stop(){active=false;pending.clear();}
    bool playing() const {return active;}
    std::vector<int16_t> step();
    uint64_t interpreted() const {return player.machine().soundCpu.interpreted;}
};
}
