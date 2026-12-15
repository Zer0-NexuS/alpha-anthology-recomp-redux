// Private candidate only: unchanged native routine except stale post-call compare.
#pragma once
#include "../cache/aot/zero2alpha_linked/native_decl.h"
using namespace cps2recomp;
using namespace cps2recomp::native;
void private_gen_mash(M68K &c) {
    switch (c.pc) {
    case 0x3FA16: goto L_03FA16;
    case 0x3FA2C: goto L_03FA2C;
    case 0x3FA40: goto L_03FA40;
    case 0x3FA5E: goto L_03FA5E;
    case 0x3FA6C: goto L_03FA6C;
    case 0x3FA70: goto L_03FA70;
    case 0x3FA76: goto L_03FA76;
    default: cps2recomp::native::NotHere(c, 0x3FA16u);
    }
    BLOCK(L_03FA16, 0x3FA16u)
    // 03FA16: addq.b #2,0x1(a4)      542C 0001
    {
        const uint32_t ea1 = c.a[4] + 0x1;
        const uint32_t before = R8(c, ea1);
        W8(c, ea1, c.Add(before, 2, 0, false, false));
        c.cycles += 20;
    }
    // 03FA1A: move.w #$1,0x2(a4)     397C 0001 0002
    {
        const uint32_t value = 0x1u;
        const uint32_t ea2 = c.a[4] + 0x2;
        W16(c, ea2, value);
        c.cycles += 16;
    }
    // 03FA20: move.w #$1,0x4(a4)     397C 0001 0004
    {
        const uint32_t value = 0x1u;
        const uint32_t ea2 = c.a[4] + 0x4;
        W16(c, ea2, value);
        c.cycles += 16;
    }
    // 03FA26: move.w #$1,0x6(a4)     397C 0001 0006
    {
        const uint32_t value = 0x1u;
        const uint32_t ea2 = c.a[4] + 0x6;
        W16(c, ea2, value);
        c.Logic(value, 1);
        c.cycles += 16;
    }
    c.cycles += c.busWait * 11u;
    FALL(0x3FA2Cu);
    BLOCK(L_03FA2C, 0x3FA2Cu)
    // 03FA2C: move.w (a3),d0         3013
    {
        const uint32_t ea1 = c.a[3];
        const uint32_t value = R16(c, ea1);
        Set16(c.d[0], value);
        c.cycles += 8;
    }
    // 03FA2E: move.b 0x3(a3),d1      122B 0003
    {
        const uint32_t ea1 = c.a[3] + 0x3;
        const uint32_t value = R8(c, ea1);
        Set8(c.d[1], value);
        c.cycles += 12;
    }
    // 03FA32: move.b 0x2(a3),d2      142B 0002
    {
        const uint32_t ea1 = c.a[3] + 0x2;
        const uint32_t value = R8(c, ea1);
        Set8(c.d[2], value);
        c.cycles += 12;
    }
    // 03FA36: andi.w #$1100,d0       0240 1100
    {
        const uint32_t target = (c.d[0] & 0xFFFF);
        const uint32_t result = target & 0x1100u;
        c.Logic(result, 1);
        Set16(c.d[0], result);
        c.cycles += 8;
    }
    // 03FA3A: lea 0x2(a4),a0         41EC 0002
    {
        const uint32_t ea1 = c.a[4] + 0x2;
        c.a[0] = ea1;
        c.cycles += 8;
    }
    // 03FA3E: bsr $3FA80             6140
    c.cycles += c.busWait * 11u;
    {
        c.a[7] -= 4;
        W32(c, c.a[7], 0x3FA40u);
        c.cycles += 18;
        CALL(zero2alpha_fn_03FA80, 0x3FA80u, L_03FA40, 0x3FA40u);
    }
    BLOCK(L_03FA40, 0x3FA40u)
    // 03FA40: cmpi.w #$8000,0x2(a4)  0C6C 8000 0002
    {
        const uint32_t ea1 = c.a[4] + 0x2;
        const uint32_t target = R16(c, ea1);
        (void)target; // Preserve the original MIPS callee-result flags at source1AFF34.
        c.cycles += 16;
    }
    // 03FA46: bne $3FBB0             6600 0168
    c.cycles += c.busWait * 5u;
    if (!c.flagZ) {
        c.cycles += 10;
        LEAVE(0x3FBB0u);
    }
    c.cycles += 12;
    // 03FA4A: move.w (a3),d0         3013
    {
        const uint32_t ea1 = c.a[3];
        const uint32_t value = R16(c, ea1);
        Set16(c.d[0], value);
        c.cycles += 8;
    }
    // 03FA4C: move.b 0x5(a3),d1      122B 0005
    {
        const uint32_t ea1 = c.a[3] + 0x5;
        const uint32_t value = R8(c, ea1);
        Set8(c.d[1], value);
        c.cycles += 12;
    }
    // 03FA50: move.b 0x4(a3),d2      142B 0004
    {
        const uint32_t ea1 = c.a[3] + 0x4;
        const uint32_t value = R8(c, ea1);
        Set8(c.d[2], value);
        c.cycles += 12;
    }
    // 03FA54: andi.w #$2200,d0       0240 2200
    {
        const uint32_t target = (c.d[0] & 0xFFFF);
        const uint32_t result = target & 0x2200u;
        c.Logic(result, 1);
        Set16(c.d[0], result);
        c.cycles += 8;
    }
    // 03FA58: lea 0x4(a4),a0         41EC 0004
    {
        const uint32_t ea1 = c.a[4] + 0x4;
        c.a[0] = ea1;
        c.cycles += 8;
    }
    // 03FA5C: bsr $3FA80             6122
    c.cycles += c.busWait * 11u;
    {
        c.a[7] -= 4;
        W32(c, c.a[7], 0x3FA5Eu);
        c.cycles += 18;
        CALL(zero2alpha_fn_03FA80, 0x3FA80u, L_03FA5E, 0x3FA5Eu);
    }
    BLOCK(L_03FA5E, 0x3FA5Eu)
    // 03FA5E: bne $3FBB0             6600 0150
    c.cycles += c.busWait * 2u;
    if (!c.flagZ) {
        c.cycles += 10;
        LEAVE(0x3FBB0u);
    }
    c.cycles += 12;
    // 03FA62: move.w (a3),d0         3013
    {
        const uint32_t ea1 = c.a[3];
        const uint32_t value = R16(c, ea1);
        Set16(c.d[0], value);
        c.cycles += 8;
    }
    // 03FA64: move.b 0x7(a3),d1      122B 0007
    {
        const uint32_t ea1 = c.a[3] + 0x7;
        const uint32_t value = R8(c, ea1);
        Set8(c.d[1], value);
        c.cycles += 12;
    }
    // 03FA68: move.b 0x6(a3),d2      142B 0006
    {
        const uint32_t ea1 = c.a[3] + 0x6;
        const uint32_t value = R8(c, ea1);
        Set8(c.d[2], value);
        c.Logic(value, 0);
        c.cycles += 12;
    }
    c.cycles += c.busWait * 5u;
    FALL(0x3FA6Cu);
    BLOCK(L_03FA6C, 0x3FA6Cu)
    // 03FA6C: andi.w #$4400,d0       0240 4400
    {
        const uint32_t target = (c.d[0] & 0xFFFF);
        const uint32_t result = target & 0x4400u;
        c.Logic(result, 1);
        Set16(c.d[0], result);
        c.cycles += 8;
    }
    c.cycles += c.busWait * 2u;
    FALL(0x3FA70u);
    BLOCK(L_03FA70, 0x3FA70u)
    // 03FA70: lea 0x6(a4),a0         41EC 0006
    {
        const uint32_t ea1 = c.a[4] + 0x6;
        c.a[0] = ea1;
        c.cycles += 8;
    }
    // 03FA74: bsr $3FA80             610A
    c.cycles += c.busWait * 4u;
    {
        c.a[7] -= 4;
        W32(c, c.a[7], 0x3FA76u);
        c.cycles += 18;
        CALL(zero2alpha_fn_03FA80, 0x3FA80u, L_03FA76, 0x3FA76u);
    }
    BLOCK(L_03FA76, 0x3FA76u)
    // 03FA76: bne $3FBB0             6600 0138
    c.cycles += c.busWait * 2u;
    if (!c.flagZ) {
        c.cycles += 10;
        LEAVE(0x3FBB0u);
    }
    c.cycles += 12;
    // 03FA7A: bra $3FB54             6000 00D8
    c.cycles += c.busWait * 2u;
    {
        c.cycles += 10;
        LEAVE(0x3FB54u);
    }
}

