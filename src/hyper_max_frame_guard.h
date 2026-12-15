#pragma once
#include "../third_party/cps2recomp/runtime/native.h"

namespace alpha {

inline constexpr uint32_t hyperMaxFrameDispatch = 0x0953DC;
inline constexpr uint32_t hyperMaxFrameDispatchOpcode = 0x303B0006;

inline constexpr uint32_t hyperMaxReactionDispatch = 0x015BA2;
inline constexpr uint32_t hyperMaxReactionDispatchOpcode = 0x323B0008;
inline constexpr uint32_t hyperMaxDefaultReaction = 0x015B9E;

inline bool useDefaultHyperMaxReaction(cps2recomp::M68K &cpu) {
    // The inherited response table has four offsets. A MAX fighter can
    // carry a larger reaction index, which uses the original neutral path.
    if ((cpu.d[0] & 0xffff) < 8) return false;
    cpu.d[0] = 0;
    cpu.Logic(0, 1);
    cpu.pc = hyperMaxDefaultReaction;
    return true;
}

inline bool rejectInvalidHyperMaxFrame(cps2recomp::M68K &cpu) {
    const auto format = static_cast<uint16_t>(cpu.d[0]);
    if (format <= 40 && (format & 1) == 0) return false;

    // The native renderer has 21 even offsets in this format table.
    // A stale transition object's frame is invisible, so return without
    // submitting any tiles when its index is outside the table.
    cpu.pc = cps2recomp::native::R32(cpu, cpu.a[7]);
    cpu.a[7] += 4;
    cpu.cycles += 16 + 2 * cpu.busWait;
    return true;
}

}
