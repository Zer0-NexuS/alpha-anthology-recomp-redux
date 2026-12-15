// Project-local correction of a verified recovered instruction operand.
#pragma once
#include <algorithm>
#include <array>
#include <cstdint>
#include <span>
#include <stdexcept>

namespace alpha {
inline constexpr uint32_t trainingPoseAddress=0xE00000;
inline constexpr std::array<uint8_t,36> trainingPoseCode{
    0x40,0xE7,0x0C,0x2D,0x00,0x02,0xC1,0x24,0x67,0x10,
    0x0C,0x2D,0x00,0x03,0xC1,0x24,0x66,0x0E,
    0x00,0x6C,0x00,0x08,0x01,0x1A,0x60,0x06,
    0x00,0x6C,0x00,0x04,0x01,0x1A,0x44,0xDF,0x4E,0x75};
inline void correctRo3Program(std::span<uint8_t> program) {
    // Original PS2 0x581310 loads host byte A5+C125. CPS2 byte lanes
    // require C125 XOR 1 = C124; the upstream C-dispatch emitter omitted it.
    constexpr std::array<uint8_t,8> expected{0x2F,0x07,0x1E,0x2D,0xC1,0x25,0x48,0x87};
    if(program.size()!=0x400000 || !std::equal(expected.begin(),expected.end(),program.begin()+0x92F00))
        throw std::runtime_error("Unexpected recovered training dispatcher");
    program[0x92F05]=0x24;
    constexpr std::array<uint8_t,6> poseExpected{0x00,0x6C,0x00,0x04,0x01,0x1A};
    if(!std::equal(poseExpected.begin(),poseExpected.end(),program.begin()+0x93038))
        throw std::runtime_error("Unexpected recovered training pose helper");
    constexpr std::array<uint8_t,6> jump{0x4E,0xF9,0x00,0xE0,0x00,0x00};
    std::copy(jump.begin(),jump.end(),program.begin()+0x93038);
}
inline void correctRo3ExtraProgram(std::span<uint8_t> program) {
    constexpr auto offset=trainingPoseAddress-0xA00000;
    if(program.size()!=0x500000 || !std::all_of(program.begin()+offset,program.begin()+offset+trainingPoseCode.size(),[](auto v){return v==0xFF;}))
        throw std::runtime_error("Native training code section overlaps existing data");
    std::copy(trainingPoseCode.begin(),trainingPoseCode.end(),program.begin()+offset);
}
}
