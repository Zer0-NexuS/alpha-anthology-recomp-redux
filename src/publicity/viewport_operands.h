// Native viewport operands only. Every stage retains its original CP Changer art.
#pragma once
#include "../../third_party/publicity-cps2recomp/machine/m68k.h"
#include "../../third_party/cps2recomp/fight/wide_ends.h"
#include <algorithm>
#include <iterator>
#include <stdexcept>
namespace alpha::publicity::viewport {
struct State {int side=0;};
inline constexpr cps2recomp::wide::Ends stageEnds[]={
 {7,7},{0,0},{7,7},{0,0},{7,7},{30,30},{0,0},{7,7},{36,36},{36,36},{0,0},{30,30},{30,30}};
// Original Great Wall far-plane bitmap: native map pixels288..959,
// relative to its288-pixel phase origin. Both palette variants share it.
// It is exposed at the right edge; other finite planes can be hidden by
// their native foreground and must keep their established phase coupling.
inline constexpr int exposedFarArtLast[]={0,0,672,0,672,0,0,0,0,0,0,0,0};
// The single-title host supplies this display policy through the CPU's existing
// host context. It is outside game RAM, instruction decoding and saved state.
inline int Side(const cps2recomp::M68K&c){return c.ownContext?static_cast<const State*>(c.ownContext)->side:0;}
inline cps2recomp::wide::Ends Ends(cps2recomp::M68K&c){
 unsigned stage=c.bus.Read16(0xffae00)/2;
 if(stage>=std::size(stageEnds))throw std::runtime_error("Invalid original CP Changer stage viewport");
 return stageEnds[stage];
}
// The stock pushbox fits the collision body, but the idle sprites extend
// further. Keep a native tile of clearance at both ends of the wide view.
inline int FighterInset(const cps2recomp::M68K&c){return Side(c)?16:0;}
inline uint16_t Origin(cps2recomp::M68K&c,uint16_t original){return uint16_t(original-Side(c)+FighterInset(c));}
inline unsigned Width(cps2recomp::M68K&c,unsigned original){return original+2*Side(c);}
inline unsigned FighterWidth(cps2recomp::M68K&c,unsigned original){return Width(c,original)-2*FighterInset(c);}
inline unsigned CullPadding(cps2recomp::M68K&c,unsigned original){return original+Side(c);}
// The stock writers saturate each sprite cell at raster column 448. With
// the right wing visible, that would stack separate cells over one another.
// Saturate at the new exclusive edge and let the renderer clip there.
inline unsigned ObjectRightLimit(const cps2recomp::M68K& c, unsigned original) {
    return original + Side(c);
}
// The original object writer folds negative X into the512-column board raster.
// In a512-column widescreen viewport that fragment would become visible at the
// opposite edge. Preserve its original signed software X for the GPU to clip.
// Apply only at the five proven X-output operands; Y keeps its native mask.
inline unsigned ObjectXMask(cps2recomp::M68K&c,unsigned original){return Side(c)?0xffffu:original;}
inline uint16_t End(cps2recomp::M68K&c,uint16_t original,bool right){
 if(!Side(c)||(c.a[6]&0xffffff)!=0xff8280)return original;
 auto ends=Ends(c);return uint16_t(int(original)+(right?-Side(c)-ends.right:Side(c)+ends.left));
}
inline void BeginCamera(cps2recomp::M68K&c){
 if(!Side(c)||(c.a[6]&0xffffff)!=0xff8280)return;
 const unsigned base=c.a[6]&0xffffff;
 int lo=c.bus.Read16(base+0x44),hi=c.bus.Read16(base+0x46);
 if(hi<lo+2*Side(c))return;auto ends=Ends(c);
 lo+=Side(c)+ends.left;hi-=Side(c)+ends.right;
 if(hi<lo)lo=hi=(lo+hi)/2;
 // Same native camera rule as Gold, before the original five-pixel tracking
 // and its original parallax/map updates. Actor coordinates are untouched.
 c.bus.Write16(base+0x20,std::clamp(int(c.bus.Read16(base+0x20)),lo,hi));
}
}
