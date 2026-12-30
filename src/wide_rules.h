// Original recovered arena instructions, with explicit 512-column operands.
// Stage-end measurements: pinned GPL-3.0 cps2recomp SFA3/SFA2 sources.
#pragma once
#include "../third_party/cps2recomp/runtime/native.h"
#include <span>
#include <stdexcept>
#include <algorithm>
#include "alpha_stage_view.h"

namespace alpha::arena {
enum class Op {SubtractOrigin, SubtractOriginA0, SubtractStageOrigin, Subtract, Compare, Add, LeftEnd, RightEnd, CameraBegin};
struct Site {uint32_t pc, fingerprint;Op op;uint8_t reg;uint16_t operand;uint8_t cycles;};
inline constexpr int side=64,width=512;
struct Ends {int left=0,right=0;static constexpr int wing=side;};
}
#include "wide_sites.h"
namespace alpha::arena {
inline std::span<const Site> sites(bool upper,bool gold,bool hyper,bool alpha2=false,bool alpha1=false,bool zero2alpha=false){
    if(hyper)return ro9Sites;
    if(upper)return ro5Sites;
    if(gold)return ro6Sites;
    if(alpha2)return ro8Sites;
    if(alpha1)return ro1Sites;
    if(zero2alpha)return ro4Sites;
    return ro3Sites;
}
inline std::pair<int,int> cameraBounds(cps2recomp::M68K &c,uint32_t base,Ends ends){
    int lo=c.bus.Read16(base+0x44)+ends.wing+ends.left,hi=c.bus.Read16(base+0x46)-ends.wing-ends.right;
    if(hi<lo)lo=hi=(lo+hi)/2;
    return {lo,hi};
}
inline bool execute(cps2recomp::M68K &c,const Site &site,Ends ends){
    using cps2recomp::native::R16;
    uint32_t value=0;auto &d=c.d[site.reg];
    const int original=site.fingerprint&0xffffu;
    const auto widthOperand=uint16_t(original+(site.operand-original)*ends.wing/side);
    if(site.op==Op::CameraBegin){
        // Put a newly selected wide mode inside its valid tracking range before
        // the original camera code reads its target. This never moves actors.
        const auto base=c.a[6]&0xFFFFFFu;
        if(base!=0xFF8280u||c.a[5]!=0xFF8000u)throw std::runtime_error("Unexpected original camera record");
        const auto [lo,hi]=cameraBounds(c,base,ends);
        const int position=c.bus.Read16(base+0x22);
        if(position<lo||position>hi){
            const bool held=site.operand&&c.bus.Read8(c.a[5]+int16_t(site.operand));
            // A round can start with its stock camera held outside the
            // authored wide interval until the fighters can move.
            const bool roundStart=c.bus.Read16(0xFF8000)==2&&c.bus.Read16(0xFF8004)==4&&
                c.bus.Read16(0xFF8008)==6&&c.bus.Read16(0xFF800C)==4;
            if(!held||roundStart)c.bus.Write16(base+0x22,std::clamp(position,lo,hi));
        }
        return false; // original TST/branch and its timing still execute
    }
    switch(site.op){
    case Op::CameraBegin:break;
    case Op::SubtractOrigin:
        value=c.Sub(d,uint16_t(R16(c,c.a[3]+site.operand)-ends.wing),1,false,false);break;
    case Op::SubtractOriginA0:
        value=c.Sub(d,uint16_t(R16(c,c.a[0]+site.operand)-ends.wing),1,false,false);break;
    case Op::SubtractStageOrigin:
        value=c.Sub(d,uint16_t(R16(c,c.a[5]+site.operand)-ends.wing),1,false,false);break;
    case Op::Subtract:value=c.Sub(d,widthOperand,1,false,false);break;
    case Op::Compare:c.Sub(d,widthOperand,1,false,false,false);value=d;break;
    case Op::Add:value=c.Add(d,widthOperand,1,false,false);break;
    case Op::LeftEnd:case Op::RightEnd:
        R16(c,c.a[6]+site.operand); // original data-access timing
        {const auto bounds=cameraBounds(c,c.a[6],ends);value=uint16_t(site.op==Op::LeftEnd?bounds.first:bounds.second);}
        c.Logic(value,1);break;
    }
    if(site.op!=Op::Compare)d=(d&0xFFFF0000u)|uint16_t(value);
    // Preserve the original instruction and bus timing. R16 accounts for its
    // data access; these two instruction words are otherwise skipped by HOOK.
    c.cycles+=site.cycles+2*c.busWait;c.pc=site.pc+4;return true;
}
// Same measured stage ends as the existing native composition. A camera held
// by an original cinematic keeps its original path; only normal tracking
// consumes these end operands.
inline int alpha3Backdrop(int stage){return stage==23||stage==36?2:stage;} // The cave's alternate palettes.
inline bool usesHyperArenas(cps2recomp::M68K &cpu,int stage,bool hyper){
    // Earlier game versions keep their original resort and temple bounds.
    return hyper&&stage<2&&cpu.bus.Read8(0xFF7E11)&&!cpu.bus.Read8(0xFF7E10);
}
inline Ends ends(int stage,bool gold,bool alpha1=false){
    if(alpha1){
        if(stage>=0&&stage<13){auto e=stage_view::alphaEnds[stage];return {e.left,e.right};}return {};
    }
    if(gold){
        constexpr Ends limits[]={{0, 0},   {10, 10}, {6, 6},   {0, 0},   {8, 10},  {0, 0},
                                           {35, 36}, {14, 12}, {7, 2},   {8, 8},   {0, 0},   {29, 36},
                                           {17, 16}, {5, 5},   {29, 29}, {19, 19}, {0, 0},   {0, 0}};
        return stage>=0&&stage<int(std::size(limits))?limits[stage]:Ends{};
    }
    stage=alpha3Backdrop(stage);
    if(stage==33)return {16,16};
    constexpr int numbers[]={0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,21,22,24,25,26,27,28,29};
    constexpr Ends limits[]={{14,14},{14,14},{50,92},{32,32},{72,59},{128,8},{0,0},{0,0},{42,42},{7,7},{4,4},{92,80},{32,30},
        {5,5},{0,0},{116,112},{15,15},{6,6},{4,4},{18,30},{6,6},{4,3},{17,17},{3,3},{123,125},{5,5}};
    for(unsigned i=0;i<std::size(numbers);++i)if(numbers[i]==stage)return limits[i];
    return {};
}

// Terrain bounds follow the original near-plane art. Finite distant planes
// have their own presentation travel and do not shorten these fighting areas.
inline Ends battleTravel(int stage, bool alpha2, bool alpha1, bool classicHyper){
    if(!alpha1&&!classicHyper&&!alpha2&&alpha3Backdrop(stage)==2)return {17,17}; // Original near-plane/floor envelope; far layers have independent travel.
    if(alpha1 || alpha2 || classicHyper)return ends(stage,alpha2,alpha1);
    switch(alpha3Backdrop(stage)){
    case 1: return {174,14};  // Ken's resort
    case 3: return {74,32};   // Charlie's hangar ceiling
    case 4: return {128,59};  // Chun-Li's market
    case 7: return {88,0};    // Guy's arches and skyline
    case 12:return {32,134};  // Dan's playground
    case 13:case 29:return {70,26}; // Sakura and Karin's shopping street
    case 15:return {47,48};   // Dhalsim's temple foreground
    case 24:return {23,10};   // E. Honda's bath house
    case 25:return ends(stage,false,false); // Native terrain ends; far planes are fitted in presentation.
    case 34:return {72,8};    // Dee Jay's club
    case 37:return {88,88};   // Balrog's casino
    }
    return ends(stage,alpha2,alpha1);
}
}
