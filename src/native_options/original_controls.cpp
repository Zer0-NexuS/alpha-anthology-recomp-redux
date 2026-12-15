#include "original_controls.h"
#include <stdexcept>

namespace alpha::native_options {

OriginalGoldControls::OriginalGoldControls(std::span<const uint8_t> module,OriginalControlProfile profile){
    const bool gemfighter=profile==OriginalControlProfile::GemFighter;
    const bool hyper=profile==OriginalControlProfile::Hyper;
    const bool upper=profile==OriginalControlProfile::Upper;
    const bool alpha3=profile==OriginalControlProfile::Alpha3;
    const bool alpha=profile==OriginalControlProfile::Alpha;
    const bool alpha2=profile==OriginalControlProfile::Alpha2;
    const bool zero2alpha=profile==OriginalControlProfile::Zero2Alpha;
    if(profile!=OriginalControlProfile::Gold&&!alpha2&&!zero2alpha&&!alpha&&!alpha3&&!upper&&!hyper&&!gemfighter)throw std::runtime_error("Unknown original controller profile");
    if(module.size()!=(gemfighter?4570880u:hyper?0x977200u:upper?0x7b0180u:alpha3?0x69c700u:alpha?0x31da00u:zero2alpha?0x58ce80u:alpha2?0x584d00u:0x592b80u))throw std::runtime_error("Original controller module size differs");
    if(gemfighter){assignmentsAt=0x70;rapidAt=0xbe;vibrationAt=0xac;actionCount=8;}
    if(hyper){assignmentsAt=0x90;rapidAt=0xc2;vibrationAt=0xb0;}
    if(upper){assignmentsAt=0x50;rapidAt=0xba;vibrationAt=0xa8;}
    if(alpha3){assignmentsAt=0x30;rapidAt=0xb6;vibrationAt=0xa4;}
    if(alpha){assignmentsAt=0x10;rapidAt=0xb2;vibrationAt=0xa0;}
    if(alpha2){assignmentsAt=0x80;rapidAt=0xc0;vibrationAt=0xae;}
    if(zero2alpha){assignmentsAt=0x40;rapidAt=0xb8;vibrationAt=0xa6;}
    constexpr std::array<uint16_t,18> originalMasks{
        0,0x100,0x200,0x400,0x1000,0x2000,0x4000,0x300,
        0x500,0x600,0x3000,0x5000,0x6000,0x700,0x7000,0x1100,0x2200,0x4400};
    constexpr std::array<uint16_t,8> gemMasks{0,0x100,0x200,0x400,0x300,0x500,0x600,0x700};
    const unsigned table=(gemfighter?0x429f10u:hyper?0x5af3d0u:upper?0x60ad40u:alpha3?0x59c000u:alpha?0x3e1c10u:zero2alpha?0x4f8540u:alpha2?0x4db940u:0x4f9690u)-0x1f0000;
    constexpr std::array<uint16_t,8> physicalMasks{0x80,0x10,0x8,0x40,0x20,0x2,0x4,0x1};
    for(unsigned i=0;i<physicalMasks.size();++i)
        if((uint16_t(module[table-16+i*2])|uint16_t(module[table-15+i*2])<<8)!=physicalMasks[i])
            throw std::runtime_error("Original controller physical table differs");
    for(unsigned index=0;index<actionCount;++index){
        const auto mask=uint16_t(module[table+index*2])|uint16_t(module[table+index*2+1])<<8;
        if(mask!=(gemfighter?gemMasks[index]:originalMasks[index]))throw std::runtime_error("Original controller action table differs");
        actionMasks[index]=((mask&0x700)>>4)|((mask&0x7000)>>5);
    }
}

uint16_t OriginalGoldControls::padWord(uint64_t physical){
    // Original byte order and the retained 4F9680 eight-button table.
    constexpr std::array<unsigned,14> masks{
        0x2000,0x8000,0x4000,0x1000,0x80,0x10,0x8,0x40,0x20,0x2,0x800,0x100,0x4,0x1};
    uint16_t result=0;
    for(unsigned bit=0;bit<masks.size();++bit)if(physical&(1ull<<bit))result|=masks[bit];
    return result;
}

uint64_t OriginalGoldControls::map(std::span<const uint8_t> image,unsigned player,uint64_t physical){
    if(image.size()!=0x3000||player>=2)throw std::runtime_error("Invalid original controller profile");
    uint64_t output=physical&0xc0f;
    // Original 4A4208..4A4234 sets Select's flag before the same mapping loop.
    // The retained native game input bridge consumes the random-selection flag.
    constexpr std::array<unsigned,8> physicalBits{4,5,6,7,8,9,12,13};
    const auto rapid=image[rapidAt+player];
    for(unsigned slot=0;slot<physicalBits.size();++slot){
        const auto assignment=image[assignmentsAt+player*8+slot];
        if(assignment>=actionCount)throw std::runtime_error("Invalid original controller assignment");
        const bool held=(physical&(uint64_t(1)<<physicalBits[slot]))!=0;
        if(rapid&(1u<<slot)){
            if(held)rapidPhase[player]^=1u<<slot;
            else rapidPhase[player]&=~(1u<<slot);
            if(!(rapidPhase[player]&(1u<<slot)))continue;
        }else if(!held)continue;
        output|=actionMasks[assignment];
    }
    return output;
}

}
