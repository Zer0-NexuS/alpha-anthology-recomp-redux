#pragma once
#include <array>
#include <cstdint>
#include <span>

namespace alpha::native_options {

enum class OriginalControlProfile { Gold, Alpha2, Zero2Alpha, Alpha, Alpha3, Upper, Hyper, GemFighter };

// Host physical inputs enter the original profile before becoming game inputs.
// The rapid phase is local input-device state, not simulated game state.
class OriginalGoldControls {
    std::array<uint16_t,18> actionMasks{};
    std::array<uint8_t,2> rapidPhase{};
    unsigned assignmentsAt=0x60, rapidAt=0xbc, vibrationAt=0xaa;
    unsigned actionCount=18;
public:
    explicit OriginalGoldControls(std::span<const uint8_t> originalModule,
                                  OriginalControlProfile=OriginalControlProfile::Gold);
    uint64_t map(std::span<const uint8_t> nativeImage,unsigned player,uint64_t physical);
    static uint16_t padWord(uint64_t physical);
    void reset(){rapidPhase={};}
    std::array<uint8_t,2> phase()const{return rapidPhase;}
    void phase(std::array<uint8_t,2> value){rapidPhase=value;}
    unsigned vibrationOffset()const{return vibrationAt;}
};

}
