#include "max/native_stage_view.h"
#include "max_ism.h"
#include "../third_party/cps2recomp/video/edge_palette.h"
#include "alpha2_stage_plan.h"
#include "scene_composition.h"
#include "video_viewport.h"
#include "widescreen_projection.h"
#include "alpha_stage_view.h"
#include "upper_scene_layout.h"
#include "battle_hud_bank.h"
#include "wide_rules.h"
#include "power_meter_fill.h"
#include "gemfighter_widescreen.h"
#include <algorithm>
#include <stdexcept>
#include "../third_party/cps2recomp/fight/wide_ends.h"
#include "../third_party/cps2recomp/video/panel_pens.h"

namespace alpha {
namespace {
// Stage measurements from the pinned GPL-3.0 cps2recomp SFA3 widescreen source.
// PS2 recovery keeps 32-bit RAM values with their halves exchanged: the integer
// camera half is FF82A2, not the arcade port's FF82A0.
struct StageScroll {int back0,back1,far0,far1;};
constexpr StageScroll stages[]={
 {24,103,330,566},{309,587,289,606},{25,102,371,524},{335,561,318,577},
 {363,531,299,596},{256,640,280,616},{256,640,256,640},{280,616,304,592},
 {297,599,383,512},{273,622,200,375},{265,630,265,630},{0,0,341,554},
 {295,601,382,513},{267,628,313,583},{0,0,280,616},{0,0,340,556},
 {290,605,290,605},{270,625,315,581},{265,630,265,630},{16,112,352,544},
 {263,632,289,611},{402,494,356,540},{314,582,333,563},{263,632,287,609},
 {284,612,256,384},{267,628,313,583}};
constexpr int numbers[]={0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,21,22,24,25,26,27,28,29};
constexpr int meterFirstRow = 200;
constexpr unsigned alpha3AnnouncementPalette = 30;

bool Alpha3Presentation(const Assets &assets) {
    return assets.isAlpha3() || assets.upper || assets.hyper;
}

int NativeObjectX(int x,uint16_t attr,int offset) {
    return ((x+((attr&0x80)?offset:0)+128-offset)&0x3ff)-128;
}

bool protectSuperMeters(const Assets &assets) {
    return assets.alpha1 || assets.alpha2Family() || assets.isAlpha3() || assets.upper;
}

int wideMeterColumn(int x,int wing=wideSide) {
    return x + (x < sourceWidth / 2 ? wideSide-wing : wideSide+wing);
}

bool panel(unsigned set,int priority,int x,int y,bool portraitArt){
    return (set>=0x15&&set<=0x18)||(set>=0x1A&&set<=0x1F)||
           (portraitArt&&priority==7&&y>=-16&&y<32&&(x<32||x>=352));
}
// Video's panel predicate is a function pointer. Its object placement callback
// runs immediately before this predicate; keep the current object's mark local
// to the rendering thread and restore it with the other presentation state.
thread_local bool currentHudObject=false;
bool markedHud(uint32_t,uint16_t){return currentHudObject;}
bool hyperMaxPowerFillObject(uint32_t tile,uint16_t attr){
    const unsigned palette=attr&31u;
    if(palette!=27u&&palette!=28u)return false;
    return (tile>=0x6b660u&&tile<=0x6b671u)||
           (tile>=0x6b680u&&tile<=0x6b6d1u)||
           (tile>=0x6b6e0u&&tile<=0x6b751u)||tile==0x6b950u||
           (tile>=0x6b9aeu&&tile<=0x6b9b4u)||
           (tile>=0x6c510u&&tile<=0x6c525u)||(tile>=0x6c530u&&tile<=0x6c540u)||
           (tile>=0x6c550u&&tile<=0x6c5d0u)||(tile>=0x6c5ecu&&tile<=0x6c610u);
}
uint32_t shadeHyperMaxPowerFill(uint32_t pixel,unsigned ism,unsigned fighter,int y){
    const unsigned rgb=pixel&0xffffffu;
    const unsigned red=rgb&255u,green=(rgb>>8)&255u,blue=rgb>>16;
    // Several cells contain both the fill and the dark track. Each ISM's
    // active palette pens keep their own hue, including the full-charge flash.
    const bool legacy=fighter>=0x30u;
    const bool compact=legacy&&fighter>=0x40u;
    const int top=legacy&&!compact?208:211;
    const int last=legacy?(compact?3:5):ism==255u?5:ism==1u?8:6;
    const bool filled=legacy?(std::max({red,green,blue})>=0xb0u):
                      ism==255u?red>=0xc0u&&red>=green&&blue<0x60u:
                      ism==1u?blue>=0x88u&&blue>red&&green>=0x55u:
                      green>=0x55u&&green>red&&green>blue;
    if(!filled||y<top||y>top+last)return pixel;
    return (pixel&0xff000000u)|alpha_power_meter_shade(rgb,8u,unsigned(y-top),unsigned(last));
}
bool InOpening(unsigned main) {
    return main==0x10||main==0x28;
}

bool Alpha2GrassShot(unsigned main,unsigned step,unsigned part) {
    return InOpening(main)&&((step==10&&part==14)||(step==12&&part==0));
}

bool Alpha3TitleReveal(unsigned cue,unsigned flags) {
    // Cues 57-59 draw the logo. The cue resets after the logo settles
    // while the title object's four completion bits remain set.
    return cue>=57||(cue==0&&flags==0x0f);
}
}

bool UsesAuthenticIntro(const NativeGame &game) {
    const auto &data=game.data();
    if(data.hyper||data.mix)return false;
    const auto &ram=game.machine().ram;
    const auto sceneWord=[&](unsigned offset){return (unsigned(ram[offset])<<8)|ram[offset+1];};
    const unsigned main=sceneWord(0x8000),sub=sceneWord(0x8004);
    if(data.gemfighter){
        if(main==0x18)return sceneWord(0x800c)<0x4c; // The title builds from white at step 4C.
        return game.machine().frame<30||(main>=0x0c&&main<=0x16)||
            (main>=0x2e&&main<=0x34);
    }
    // The power-on QSound and Capcom screens are separate from the
    // cinematic task. Their title logos and fades use the original canvas.
    if(main>=6&&main<=14)return true;
    if(!InOpening(main))return false;
    if(data.alpha1)return sub<10;
    // Alpha 2's final cinematic is the Ryu and Ken face-off. Step 14
    // carries that forward into the animated title.
    if(data.alpha2Family())return sub<12&&!Alpha2GrassShot(main,sub,sceneWord(0x8008));
    if(data.isAlpha3()||data.upper){
        // The short attract-loop return only fades the previous title.
        if(main==0x28&&sceneWord(0x8006)==0&&sub<=4)return false;
        // Cue 56 starts Ryu's final rising punch. Both original scripts
        // immediately follow it with the animated title in cues 57-59.
        if(sub!=2)return sub<2;
        const unsigned cue=ram[0x800b];
        if(cue==56)return sceneWord(0x8014)!=0; // Outgoing caption can survive the cue change.
        return cue<56&&!Alpha3TitleReveal(cue,ram[0x8017]);
    }
    return true;
}

static void DrawHyperHealth(cps2recomp::Video &video, int line, bool wide, bool gradient, bool arcade,
                               uint32_t *panelRow, uint32_t *authenticRow) {
    using namespace hyper_max_hud;
    using cps2recomp::native_video::kPanelPenPixel;
    video.wide={};
    video.layerMask=1;
    video.markObjects=true;
    video.markLayers=cps2recomp::native_video::panelPenMask(1u<<2);
    // Standard Alpha 3's HUD page starts at 19200, HYPER's at 6b600.
    // Remap only the predicates. Keep the original cells and palette.
    video.panelObject=arcade ? +[](uint32_t t,uint16_t a){return liveFill(t+0x52400u,a);} : liveFill;
    video.placeObject=[arcade](uint32_t tile,uint16_t attr,int&,int&){
        return healthStrip(tile+(arcade?0x52400u:0u),attr);
    };
    std::array<uint32_t,sourceWidth> strip;
    video.RenderLine(line,strip.data());

    for(unsigned side=0;side<2;++side){
        const int half=int(side)*sourceWidth/2;
        const auto live=[&](int x){return (strip[x]&kPanelPenPixel)!=0;};
        int first=half,last=half+sourceWidth/2;
        while(first<last&&!live(first))++first;
        while(last>first&&!live(last-1))--last;
        const int wideFirst=wideBoundary(first),wideLast=wideBoundary(last);
        for(int x=half;x<half+sourceWidth/2;++x){
            if(!(strip[x]&0x80000000u))continue;
            // Standard HYPER keeps the native solid-yellow live pen and damage
            // palette. Widen only its geometry. MAX retains the RGB555 ramp.
            const bool shade=gradient&&live(x)&&line>=fillTop&&line<fillBottom;
            const uint32_t native=shade?fillColour(side?last-1-x:x-first,last-first,side):strip[x]&0xffffffu;
            if(shade)authenticRow[x]=native|0x40000000u;
            if(!wide)continue;
            for(int dest=wideBoundary(x);dest<wideBoundary(x+1);++dest){
                const auto rgb=shade?fillColour(side?wideLast-1-dest:dest-wideFirst,wideLast-wideFirst,side):native;
                panelRow[dest]=rgb|0xc0000000u;
            }
        }
    }
}

static void DrawSceneLine(NativeGame &game,SceneFrame &frame,std::vector<uint32_t> &panelPixels,
                          uint32_t *authenticHealth,int line) {
    auto &machine=game.machine();
    auto &v=machine.video;
    struct Restore {
        cps2recomp::Video &v; cps2recomp::Video::Wide wide;
        std::function<bool(uint32_t,uint16_t,int&,int&)> place;
        std::function<bool(int,int,int,int,uint16_t&,uint16_t&)> tile;
        unsigned layers,marks;bool objects,front,keepsY;
        bool (*predicate)(uint32_t,uint16_t);bool previousHud;
        decltype(cps2recomp::Video::layerProbe) probe;
        ~Restore(){v.wide=wide;v.placeObject=std::move(place);v.tileOverride=std::move(tile);v.layerMask=layers;v.markLayers=marks;v.markObjects=objects;v.markFront=front;v.placeObjectKeepsY=keepsY;v.panelObject=predicate;v.layerProbe=probe;currentHudObject=previousHud;}
    } restore{v,v.wide,v.placeObject,v.tileOverride,v.layerMask,v.markLayers,v.markObjects,v.markFront,v.placeObjectKeepsY,v.panelObject,currentHudObject,v.layerProbe};
    const bool alpha1=game.data().alpha1;
    int stage=machine.Read16(alpha1?0xFFAE00:0xFF8100)/2,index=-1;
    const bool gold=game.data().gold;
    const bool alpha2=game.data().alpha2;
    const bool zero2alpha=game.data().zero2alpha;
    const bool alpha2Family=game.data().alpha2Family();
    const int backdrop=arena::alpha3Backdrop(stage);
    for(unsigned i=0;i<std::size(numbers);++i)if(numbers[i]==backdrop)index=i;
    int camera=machine.Read16(0xFF82A2),lo=machine.Read16(0xFF82C4),hi=machine.Read16(0xFF82C6);
    const bool dhalsimWide=stage==15&&!alpha1&&!alpha2Family&&game.wideGameplay();
    const bool fullTerrain=(!alpha1&&alpha2Family&&stage==15)||(!alpha1&&!alpha2Family&&(backdrop==2||stage==25||stage==35));
    const auto stageEnds=(dhalsimWide||fullTerrain)
        ? arena::battleTravel(stage,alpha2Family,alpha1,false)
        : arena::ends(stage,alpha2Family,alpha1);
    const int side=stageEnds.wing;
    const cps2recomp::wide::Ends ends{stageEnds.left,stageEnds.right};
    // On these Upper stages the CPU briefly advances its camera word
    // beyond the battle stop before it publishes a new layer origin.
    // Use the same legal interval as the game for the projected line.
    // Never write the camera, fighter coordinates or parallax registers.
    if(game.data().upper && !game.data().hyper && game.wideGameplay()){
        switch(stage){
        case 24: case 25: case 26: case 27: case 28: case 29:
        case 32: case 33: case 35: case 36: case 38: case 39: {
            const auto battle=arena::battleTravel(stage,false,false,false);
            const int first=lo+battle.wing+battle.left;
            const int last=hi-battle.wing-battle.right;
            if(first<=last) camera=std::clamp(camera,first,last);
            break;
        }
        }
    }
    int shift=hi>=lo+2*side?cps2recomp::wide::ViewShift(camera,lo,hi,side,ends):0;
    if(game.data().isAlpha3() && game.wideGameplay() && hi>lo)
        shift=alpha_max_stage_background_shift(stage,camera,lo,hi);
    int backgroundShift=shift;
    v.wide={};v.wide.side=side;for(auto &scroll:v.wide.scroll)scroll=shift;
    std::array<uint16_t,3> zero;
    const auto blank=game.data().transparentTiles;
    for(unsigned plane=0;plane<3;++plane)zero[plane]=game.resourceMap().PlaneCodeForRender(plane,0);
    // The PS2 draw window leaves code/attribute zero in unused cache cells.
    // Their recovered tile-zero mapping is HUD art. Suppress those only in the
    // extra columns and leave the authored backdrop visible.
    if(alpha1){
        const auto view=stage_view::alphaView(stage,camera,lo,hi);
        shift=view.actors;backgroundShift=view.background;
        v.wide.scroll[0]=0;
        v.wide.scroll[1]=view.background;v.wide.scroll[2]=view.far;
    }else if(alpha2Family&&stage>=0&&stage<18&&hi>lo){
        // Original near terrain owns camera travel. Keep each finite distant
        // plane inside its separately measured native art envelope.
        constexpr StageScroll originalAlpha2Planes[]={{304,592,272,368},{0,0,280,616},{27,357,0,0},{206,592,352,544},{280,616,0,0},{0,0,304,592},{273,622,352,544},{8,376,336,496},{308,587,308,587},{0,0,362,533},{16,112,352,544},{337,558,305,334},{313,583,332,564},{358,538,403,493},{30,97,381,514},{373,522,282,357},{268,628,280,616},{256,640,256,640}};
        const auto &s=originalAlpha2Planes[stage];
        const int from=game.wideGameplay()?lo+side+ends.left:lo;
        const int to=game.wideGameplay()?hi-side-ends.right:hi;
        for(unsigned plane:{0u,2u}){
            const int a=plane==0?s.back0:s.far0,b=plane==0?s.back1:s.far1;
            const int span=b-a;
            if(span<=0)continue;
            v.wide.scroll[plane]=cps2recomp::wide::FarScroll(span,hi-lo,camera,lo,hi,from,to,side,ends);
            if(span<2*side){
                v.wide.plateLayer=plane;
                v.wide.plateSourceWidth=sourceWidth+span;
                v.wide.plateBottom=192;
            }
        }
    }else if(!alpha2Family&&index>=0&&hi>lo){
        const auto &s=stages[index];
        int from=game.wideGameplay()?lo+side+ends.left:lo,to=game.wideGameplay()?hi-side-ends.right:hi;
        if(game.data().isAlpha3()&&game.wideGameplay())
            alpha_max_stage_camera_bounds(stage,lo,hi,&from,&to);
        if(s.back1>s.back0)v.wide.scroll[0]=cps2recomp::wide::FarScroll(s.back1-s.back0,hi-lo,camera,lo,hi,from,to,side,ends);
        // Fit the authored distant plate and keep its lower edge registered.
        switch(backdrop){
            case 2: {
                // Retain full terrain travel; fit the original 480-dot distant
                // plate with four dots of parallax, entirely within its art.
                constexpr int paintLeft=32,source=476;
                const int motion=std::clamp(camera-from,0,std::max(1,to-from))*4/std::max(1,to-from);
                v.wide.plateSourceWidth=source;v.wide.plateBottom=192;
                v.wide.scroll[0]=int(int16_t(machine.cpsA[6]))+(wideWidth-source)/2-paintLeft-motion;
                break;
            }
            case 25: {
                // Keep the original near trees and floor on their full camera.
                // The two distant planes share the same native texel origin;
                // their finite art has four texels of independent travel.
                const int span=std::max(1,to-from);
                const int origin=400+std::clamp(camera-from,0,span)*4/span;
                v.wide.scroll[0]=int(int16_t(machine.cpsA[6]))-origin;
                break;
            }
            case 22: // The windmills have a fixed 480 by 176 sky plate.
                v.wide.plateSourceWidth=480;
                v.wide.plateBottom=176;
                break;
        }
        // Sagat's statue spans the two draw planes. Their offsets must agree.
        if(stage==11){
            // Slide only the original sky behind the statue's silhouette.
            const int progress=std::clamp(camera-412,0,84);
            v.wide.scroll[0]=-84-progress*30/84;
        }else if(s.far1>s.far0){
            v.wide.scroll[2]=cps2recomp::wide::FarScroll(s.far1-s.far0,hi-lo,camera,lo,hi,from,to,side,ends);
        }
        if(backdrop==2||backdrop==25){
            const int span=std::max(1,to-from);
            const int origin=(backdrop==2?348:400)+std::clamp(camera-from,0,span)*4/span;
            v.wide.scroll[2]=int(int16_t(machine.cpsA[10]))-origin;
        }
        if(game.data().hyper&&!game.data().hyperMax&&stage==2&&game.wideGameplay()){
            // Original HYPER Stage02 uses its own native sky/ice-terrain
            // maps, not Alpha3's similarly numbered background envelope.
            // This original 32-dot terrain map has exactly 512 authored
            // columns at its current native scale. No extra independent
            // travel is safe: drawing beyond either edge loses original
            // scenery even if the sky masks the black gap. Keep the complete
            // finite terrain art in view, without changing the projection,
            // independent sky/near travel, fighter motion, HUD or 4:3.
            constexpr int firstArt=0,lastArt=0,nativePhase=0;
            const int nativeScroll=int(int16_t(machine.cpsA[10]));
            const int origin=std::clamp(nativeScroll+nativePhase,firstArt,lastArt);
            v.wide.scroll[2]=64-side+nativeScroll-origin;
        }
    }
    if(alpha2Family&&stage==15&&hi>lo){
        const int from=lo+side,to=hi-side;
        v.wide.scroll[0]=cps2recomp::wide::FarScroll(149,384,camera,lo,hi,from,to,side,{});
        v.wide.plateLayer=2;v.wide.plateSourceWidth=448;v.wide.plateBottom=192;
        v.wide.scroll[2]=cps2recomp::wide::FarScroll(75,384,camera,lo,hi,from,to,32,{});
    }
    if(dhalsimWide){
        // The original sky covers columns 48..479. Fit 428 of those texels
        // across the view and leave four texels of independent travel.
        constexpr int skyTravel=4;
        const int first=lo+side+ends.left;
        const int span=std::max(1,hi-side-ends.right-first);
        const int motion=std::clamp(camera-first,0,span)*skyTravel/span;
        constexpr int paintLeft=48,paintWidth=432;
        v.wide.plateSourceWidth=paintWidth-skyTravel;
        v.wide.plateBottom=192;
        const int inset=(wideWidth-v.wide.plateSourceWidth)/2;
        v.wide.scroll[0]=machine.cpsA[6]+inset-paintLeft-motion;
    }
    if(stage==35&&(game.data().upper||game.data().hyper)){
        // Only the distant cloud layer has narrower artwork than the view.
        // Keep four pixels of its original motion across the arena travel.
        const int progress=std::clamp(camera-320,0,256);
        v.wide.scroll[2]=-18+progress*73/256;
        v.wide.plateLayer=2;
        v.wide.plateSourceWidth=464;
        v.wide.plateBottom=144;
        if(game.data().upper&&!game.data().hyper){
            // Bound only the independent distant layer's original-map
            // origin using actual full-route raster/map coverage. Retain
            // the recovered 464-texel projection and vertical pivot,
            // full near terrain/camera travel, native objects and 4:3.
            // Do not extend, mirror or resample more art to hide gaps.
            constexpr int firstArt=9,lastArt=32,nativePhase=25;
            const int nativeScroll=int(int16_t(machine.cpsA[10]));
            const int origin=std::clamp(nativeScroll+nativePhase,firstArt,lastArt);
            v.wide.scroll[2]=int(int16_t(machine.cpsA[10]))+(wideWidth-v.wide.plateSourceWidth)/2-origin;
        }
    }
    if(alpha2Family&&stage==10&&game.wideGameplay()){
        // Keep the original sky cutouts behind the forest. The top painted
        // band has four texels of independent travel inside x56..415.
        constexpr int paintLeft=56,paintWidth=360,skyTravel=4;
        const int from=lo+side+ends.left,to=hi-side-ends.right;
        const int span=std::max(1,to-from);
        const int motion=std::clamp(camera-from,0,span)*skyTravel/span;
        v.wide.plateLayer=0;v.wide.plateSourceWidth=paintWidth-skyTravel;
        v.wide.plateBottom=0;
        v.wide.scroll[0]=int(int16_t(machine.cpsA[6]))+(wideWidth-v.wide.plateSourceWidth)/2-paintLeft-motion;
    }
    // Preserve native vertical registration when fitting a finite distant plate.
    if(alpha2Family&&v.wide.plateSourceWidth>0)v.wide.plateBottom=line;
    // Preserve original registration below the near-plane cave, alley and cafe cutouts.
    if(alpha2Family&&stage==2)v.wide.scroll[0]=shift;
    if(alpha2Family&&(stage==8||stage==12))v.wide.scroll[0]=v.wide.scroll[2]=shift;
    // Guy's distant shop facade has cutouts registered under the original pillars.
    if(alpha2Family&&stage==7)v.wide.scroll[2]=0;
    // Ryu's two distant planes share one authored paint envelope. Keep their
    // cutouts registered, with48 texels of travel in the original480-texel plate.
    if(alpha2Family&&stage==0){
        constexpr int source=432,paintLeft=272,travel=48;
        const int first=lo+side+ends.left,last=hi-side-ends.right;
        const int span=std::max(1,last-first);
        const int motion=std::clamp(camera-first,0,span)*travel/span;
        // The original upper raster reserve keeps the lower joint behind the snow during camera rise.
        v.wide.plateLayer=-2;v.wide.plateSourceWidth=source;v.wide.plateBottom=-96;
        v.wide.scroll[0]=v.wide.scroll[2]=int(int16_t(machine.cpsA[10]))+(wideWidth-source)/2-paintLeft-motion;
    }
    const int stagePlanInset=(v.wide.plateLayer==0||v.wide.plateLayer==-2)&&v.wide.plateSourceWidth>0&&v.wide.plateSourceWidth<wideWidth?(wideWidth-v.wide.plateSourceWidth)/2:0;
    const int stagePlanSide=side-stagePlanInset;
    const int stagePlanShift=v.wide.scroll[0];
    const int marketForegroundOrigin=(machine.cpsA[6]&0x1ff)-stagePlanShift+stagePlanInset;
    const size_t programBytes=game.data().rom.program.size();
    // Scrolling Upper foregrounds use a 64-column video ring. Resolve
    // an exposed cell by its world block so the next stream update
    // cannot substitute the tile on the opposite side. The official
    // map selector stores byte indices in swapped pairs. A layout
    // may have nonconsecutive pages, as on the terrace.
    const bool originalUpperWide=game.data().upper && !game.data().hyper && game.wideGameplay();
    // The Upper jungle's two background planes share a painted
    // interval [400,880). Keep the original four dots of pan inside
    // that interval. Only these layers use the common projection.
    // The floor, actors and camera retain their entire travel.
    const bool upperJungle=originalUpperWide && stage==25 && hi>lo;
    if(upperJungle){
        constexpr int source=476;
        constexpr int inset=(wideWidth-source)/2;
        v.wide.plateLayer=-2;
        v.wide.plateSourceWidth=source;
        v.wide.plateBottom=192;
        v.wide.scroll[0]+=inset;
        v.wide.scroll[2]+=inset;
    }
    const bool upper09=stage==9 && originalUpperWide;
    const bool playground=stage==12 && originalUpperWide;
    // Check each layout against the three actual block pages for this
    // stage. In particular the second market has its own sign and rail.
    const auto pagesForStage=[](int id)->std::array<unsigned,3>{
        switch(id){
        case 24: return {3u,4u,5u};
        case 25: return {17u,18u,19u};
        case 26: return {46u,47u,48u};
        case 27: return {49u,50u,51u};
        case 28: return {43u,44u,45u};
        case 29: return {87u,88u,89u};
        case 33: return {94u,95u,96u};
        case 38: return {103u,104u,105u};
        default: return {};
        }
    };
    const auto selectedPages=pagesForStage(stage);
    const bool verifiedRing=originalUpperWide &&
        ((stage>=6 && stage<=9) || stage==12 || stage==13 || stage==16 || stage==17 ||
         selectedPages[0]!=0u);
    std::array<unsigned,3> upperPages{};
    bool useRing=false;
    if(verifiedRing && programBytes>=0x1de270u+80u &&
       machine.Read8(0x1de221u+2u*stage)==2){
        const unsigned slot=0x1de270u+2u*stage;
        const unsigned plan=0x1de270u+machine.Read16(slot);
        if(plan+8u<=programBytes){
            useRing=true;
            for(unsigned i=0;i<upperPages.size();++i){
                const unsigned page=machine.Read8((plan+5u+i)^1u);
                if(selectedPages[0]!=0u && page!=selectedPages[i])useRing=false;
                upperPages[i]=0x131b70u+page*128u;
                if(upperPages[i]+128u>0x1356f0u)useRing=false;
            }
        }
    }
    // The storm stage draws the far hillside and the rocks against
    // the same ground contour. A one-dot phase difference opens a
    // seam on motion. Keep the original ground scroll for all three.
    // At either stop a one-line camera overshoot can precede the
    // map registers. The dock, storm, windmill and cave use the
    // native ground register. Keep their stop rows at that origin.
    // Native objects are already positioned relative to that same
    // stop. An additional camera shift splits a moving fighter for
    // one scanline. Keep the native object origin on the stop row.
    if(originalUpperWide && (stage==17 || stage==21 || stage==22 || stage==23) &&
       (camera<lo+side+ends.left || camera>hi-side-ends.right)){
        v.wide.scroll[1]=0;
        shift=0;
    }
    if((stage==10 || stage==21) && originalUpperWide){
        v.wide.scroll[0]=v.wide.scroll[1];
        v.wide.scroll[2]=v.wide.scroll[1];
    }
    // The original distant sky and roofs occupy [256,768). In a 512-dot
    // view there is no horizontal margin. Keep the window lattice and
    // terrace floor on their own scroll, including the native row effects.
    if(upper09) v.wide.scroll[2]=int(machine.cpsA[10])-256;
    // The playground sky spans [390,912). Across the 30-dot far
    // register range, ten source dots remain for a 512-dot window.
    // Only this layer changes travel. Leave the swing, fence, and
    // ground on their original independent motion.
    if(playground){
        const int original=int(machine.cpsA[10]);
        const int travel=std::clamp((original-351+1)/3,0,10);
        v.wide.scroll[2]=original-(390+travel);
    }
    // Market foreground cutouts share the street's raster origin.
    // Independent rounding splits their outlines at the right stop.
    if(originalUpperWide && stage==13) v.wide.scroll[0]=v.wide.scroll[1];
    // The station backdrop spans [320,960). Map the original 224-dot
    // register sweep onto the 128 spare dots around its 512-dot view.
    // Trains and the platform keep their own scroll and animation.
    if(originalUpperWide && stage==14){
        const int reg=int(machine.cpsA[10]);
        const int pan=(std::clamp(reg-272,0,224)*4+3)/7;
        v.wide.scroll[2]=reg-(320+pan);
    }
    // Gen's skyline runs from 256 through 863. The 512-dot view
    // leaves 96 dots to pan over the original 168-dot scroll.
    // Keep the dock and the boat on their own original registers.
    if(originalUpperWide && stage==17){
        const int reg=int(machine.cpsA[10]);
        const int pan=(std::clamp(reg-300,0,168)*4+3)/7;
        v.wide.scroll[2]=reg-(256+pan);
    }
    if(originalUpperWide && stage==22){
        // The existing sky viewport uses all 480 painted dots at
        // [16,496). Track its native register even during a pan.
        v.wide.scroll[0]=int(int16_t(machine.cpsA[6]));
        // The distant landscape is [352,928). Map all 104 observed
        // register steps onto its 64 spare dots, independently of
        // the original foreground register and fighter positions.
        const int reg=int(machine.cpsA[10]);
        const int motion=(std::clamp(reg-329,0,104)*8+6)/13;
        v.wide.scroll[2]=reg-(352+motion);
    }
    const int wrappedOrigin=stage==6 ? (machine.cpsA[10]&0x7ff)-v.wide.scroll[2]
                                  : ((machine.cpsA[6]-v.wide.scroll[0]+(upperJungle?(wideWidth-v.wide.plateSourceWidth)/2:0))&511);
    // Upper 38 reaches the rightmost legal origin at ring column 0.
    const int upperOrigin=stage==38 && wrappedOrigin==0 ? 512 : wrappedOrigin;
    const int upperFirst=stage==7 ? 320 : stage==8 ? 288 : 256;
    // The recumbent statue separates three sky openings. Beyond column
    // 59 the 512-dot sky page runs out of art. Place the right opening
    // over the unused sky behind the statue. The 34-cell change preserves
    // the original 16-dot pairs, scroll rate and relative jump motion.
    const int statueSky=(stage==11 && originalUpperWide)
        ? (int(machine.cpsA[6])-v.wide.scroll[0])&511 : -1;
    v.tileOverride=[=,&machine](int plane,int column,int row,int x,uint16_t &code,uint16_t &attr){
        if(plane==0 && statueSky>=0 && row>=32 && row<=40){
            const int source=statueSky+x;
            if(source>=480 && source<640 && (source&7)==0 && ((source>>3)&63)==column){
                const unsigned skyColumn=unsigned(source-272)>>3;
                const unsigned index=(row&31)+(skyColumn<<5)+((row&32)<<6);
                const unsigned base=(unsigned(machine.cpsA[1])*256)&~0x3fffu&0x3ffffu;
                if(base+index*4+3<machine.videoRam.size()){
                    const auto *tile=machine.videoRam.data()+base+index*4;
                    code=(unsigned(tile[0])<<8)|tile[1];
                    attr=(unsigned(tile[2])<<8)|tile[3];
                    if(!attr && code==zero[0])code=blank[0];
                    return true;
                }
            }
        }
        if(useRing && plane==0 && row>=32 && row<64 &&
           upperOrigin>=upperFirst && upperOrigin<=512){
            const int sx=upperOrigin+x;
            if(sx>=256 && sx<1024 && (sx&7)==0 && ((sx>>3)&63)==column){
                const unsigned worldX=unsigned(sx-256);
                const unsigned block=((worldX>>5)&7u)*8u+(unsigned(row)-32u)/4u;
                const unsigned cell=upperPages[worldX>>8]+block*2u;
                constexpr unsigned cells=0x1356f0u;
                if(cell+2<=programBytes){
                    const unsigned index=machine.Read16(cell);
                    const unsigned addr=cells+64u*index+4u*(((worldX>>3)&3u)*4u+(unsigned(row)&3u));
                    // Keep the verified per-stage block ranges as a data guard.
                    const bool validBlock=index==0 ||
                        (stage==6 && index<=332u) ||
                        (stage==7 && index>=1318u && index<=1403u) ||
                        (stage==8 && index>=877u && index<=949u) ||
                        (stage==9 && ((index>=340u && index<=428u) ||
                                     (index>=1922u && index<=1948u))) ||
                        (stage==12 && index>=2004u && index<=2135u) ||
                        (stage==13 && index>=950u && index<=1082u) ||
                        (stage==16 && index>=1801u && index<=1921u) ||
                        (stage==17 && index>=1638u && index<=1684u) ||
                        (stage==24 && ((index>=67u && index<=194u))) ||
                        (stage==25 && (index==497u || (index>=511u && index<=610u))) ||
                        (stage==26 && (index==556u || (index>=1439u && index<=1540u))) ||
                        (stage==27 && ((index>=1541u && index<=1637u))) ||
                        (stage==28 && ((index>=1404u && index<=1438u))) ||
                        (stage==29 && ((index>=950u && index<=991u) || (index>=994u && index<=997u) || (index>=1001u && index<=1005u) || (index>=1007u && index<=1017u) || (index>=1020u && index<=1024u) || (index>=1027u && index<=1082u) || (index>=2423u && index<=2431u))) ||
                        (stage==33 && ((index>=2473u && index<=2521u))) ||
                        (stage==38 && ((index>=2711u && index<=2793u)));
                    if(validBlock && addr+4<=programBytes){
                        attr=machine.Read16(addr);
                        code=machine.Read16(addr+2);
                        return true;
                    }
                }
            }
        }
        if(alpha2Family&&plane==0&&alpha2_stage_plan::tile(machine,programBytes,column,row,x,stagePlanSide,stagePlanShift,code,attr,alpha2?0xff2b50u:0xff2b90u))return true;
        // Chun-Li's market stall occupies the left side of this 512-pixel
        // foreground page. The right wing can wrap back onto pieces of it.
        const bool wrappedMarketStall=alpha2Family&&stage==4&&plane==0&&
            x>=stagePlanSide+sourceWidth+stagePlanShift&&marketForegroundOrigin+x>=512;
        if(wrappedMarketStall||(!attr&&code==zero[plane])){code=blank[plane];return true;}
        return false;
    };
    int regX=machine.objectRegs[4],regY=machine.objectRegs[5];
    // The shared HYPER wide layout includes portrait/name grouping, life
    // gauges, power shading and airborne actor classification. In 4:3
    // only the fan edition uses the alternate health renderer.
    const bool hyperLayout=game.data().hyperMax||(game.data().hyper&&game.wideGameplay());
    const auto portraitEdition=game.data().upper?battle_hud_bank::Edition::Upper:
        game.data().hyper?battle_hud_bank::Edition::Hyper:battle_hud_bank::Edition::Alpha3;
    auto isHud=[=](uint32_t tile,uint16_t attr,int x,int y){
        // All fighter banks can reach the portrait band during a wall jump.
        // Keep fighter palettes and the added actors in the world pass.
        // Shared ROUND/KO matte tiles keep their original HUD classification.
        if(hyperLayout&&hyper_max_hud::fighterObject(tile,attr))return false;
        if(alpha1){const unsigned set=attr&31;return set>=0x1a&&!(set==31&&tile>=0x1b7a0&&tile<0x1b7b0);}
        // Gold uses fixed sprite banks. Its HUD is in e529/slot 1, local
        // 1400..186F, mapped at68000. From1870 onward are native scenery
        // tiles, including Charlie's runway. Faces use fighter palettes, so a
        // palette-only test would detach portraits from their bars and timer.
        if(gold){
            if(tile>=0x69400&&tile<0x69870)return true;
            // Gold puts Cammy's small battle portrait and label in a separate
            // bank. Keep their native order with the timer and life strip.
            return ((x>>13)&7)==7&&((tile>=0x6af20&&tile<=0x6af23)||
                (tile>=0x6af30&&tile<=0x6af32)||(tile>=0x6aea6&&tile<=0x6aeab));
        }
        // Alpha2/Zero2Alpha's slot1 HUD starts at local3600. The native
        //3C70..3CFF cells are Charlie's runway foreground, so keep those
        // with the stage; treating them as HUD moves/splits the floor.
        // A palette-only predicate also catches scenery objects.
        if(alpha2||zero2alpha)return tile>=0x6B600&&tile<0x6BC70;
        int px=((x+((attr&0x80)?regX:0)+64-regX)&0x3FF)-64;
        int py=((y+((attr&0x80)?regY:0)+16-regY)&0x3FF)-16;
        if(hyperLayout&&(x>>13)==7&&py>=-16&&py<32&&
           (px<48||px>=320)&&((attr&31)<0x15||(attr&31)==0x16))return true;
        // The old top-corner position test also selected live fighter and
        // scenery tiles. Qualify that fallback by original mapped artwork;
        // preserve the existing HYPER MAX guard and all palette-led HUD.
        const bool portraitArt=hyperLayout||battle_hud_bank::portraitPositionEligible(portraitEdition,tile);
        return panel(attr&0x1F,(x>>13)&7,px,py,portraitArt);
    };
    // Some builds enter the result step while the row is still moving.
    // Detect the actual six-tile KO art on this scanline, so the extension
    // starts and ends with the row even across a change of battle step.
    const uint32_t koFirst=game.data().hyper?0x6961au:game.data().upper?0x6a21au:0x1721au;
    const bool allowKO=game.wideGameplay() && Alpha3Presentation(game.data());
    const auto knockoutCell=[=](uint32_t tile,uint16_t attr){
        return allowKO && (attr&31)==alpha3AnnouncementPalette && tile-koFirst<6u;
    };
    bool hasKO=false;
    bool hasHud=alpha1; // Alpha's connected HUD is its first scroll screen.
    v.markObjects=false;v.markFront=false;v.markLayers=0;v.placeObjectKeepsY=true;
    if(alpha1)v.layerMask&=~2u;
    v.placeObject=[=,&hasHud,&hasKO](uint32_t tile,uint16_t attr,int &x,int &y){
        if(isHud(tile,attr,x,y)){
            hasHud=true;
            if(knockoutCell(tile,attr))hasKO=true;
            return false;
        }
        const unsigned set=attr&31;x+=alpha1&&(set==0x18||set==0x19)?backgroundShift:shift;return true;};
    // Upper battle HUD shares the native object list with fighters, stage
    // props and the ROUND overlay. Keep their priority at each destination
    // pixel, including where an entrance passes in front of the gauges.
    if(originalUpperWide && !hyperLayout && line<hyper_max_hud::rows){
        v.wide.coverObject=cps2recomp::native_video::upperHealthStrip;
        v.placeObject=[=](uint32_t tile,uint16_t attr,int &x,int &y){
            const int px=NativeObjectX(x,attr,regX);
            const int top=((y+16-((attr&0x80)?0:regY))&0x3ff)-16;
            const unsigned pal=attr&31;
            const bool face=(pal==0||pal==5) && ((x>>13)&7)==7 &&
                top>=-16 && top<=16 && (px==0||px==16||px==32||
                    px==336||px==352||px==368) &&
                battle_hud_bank::portraitPositionEligible(portraitEdition,tile);
            const bool name=pal==22 && top>=-16 && top<=19 &&
                (px<128||px>=256) && ((tile>=0x6c2f4u&&tile<=0x6c40bu)||
                                       (tile>=0x6c498u&&tile<=0x6c49fu)||
                                       (tile>=0x6d020u&&tile<0x6d040u));
            if(face||name)x+=px<sourceWidth/2?-wideSide:wideSide;
            else if(!isHud(tile,attr,x,y))x+=shift;
            else if(px<=-16||px>=sourceWidth)return false;
            return true;
        };
    }
    // Keep the original 224-line stage height. Widen the native maps and
    // non-HUD object view horizontally; final presentation retains CPS-2 PAR.
    auto *destination=frame.pixels.data()+line*wideWidth;
    {
        // The resort's 16- and 32-dot layers share interlocking bridge
        // and palm cutouts. Keep their original horizontal registration,
        // including the floor's own row scroll. At jump height, the
        // 8-dot background must follow the same original vertical plane.
        // This override lasts only through synchronous stage rendering.
        // Restore the source register before any HUD render or CPU work.
        struct StageRow {
            uint16_t &value;
            const uint16_t original;
            ~StageRow(){if(value!=original)value=original;}
        } stageRow{machine.cpsA[7],machine.cpsA[7]};
        // The game swaps scroll 3 to the 384x224 super-KO plate. Its
        // layer ordering and map select the effect on the actual raster,
        // including the first and last scanouts during the KO state.
        const unsigned control=machine.cpsB[game.data().rom.board.layerControl/2];
        const bool superFinish=game.wideGameplay() && machine.cpsA[11]==0 &&
            (alpha1 ? control==0x0d8e && machine.cpsA[3]==0x9100 && machine.cpsA[10]==0 :
                      control==0x390e && machine.cpsA[3]==0x9080) &&
            machine.Read16(0xff800c)==(alpha1||alpha2Family?4u:8u);
        if(superFinish){
            // Apply the same 4/3 zoom along both axes about (192,112).
            // The standard plate sampler takes [28,196) vertically.
            // Keep the original sprite priority and screen coordinates.
            v.wide.plateLayer=2;
            v.wide.plateSourceWidth=sourceWidth;
            v.wide.plateBottom=sourceHeight/2;
            v.wide.scroll[2]=0;
        }
        if(!superFinish&&stage==1&&game.data().upper&&!game.data().hyper&&game.wideGameplay()){
            v.wide.scroll[2]=v.wide.scroll[1];
            stageRow.value=uint16_t((stageRow.original&~0x1ffu)|(machine.cpsA[9]&0x1ffu));
        }
        // Upper 15 switches slot 31 of scroll 2 to the tree before
        // the last stone cells leave a wide display. The two original
        // 15-color sets share no pixels inside the retail viewport.
        if(originalUpperWide && stage==15 && programBytes>=0x1d8b10u &&
           machine.Read16(0x1d8aceu)==1 && machine.Read16(0x1d8b0eu)==3){
            cps2recomp::EdgePalette edge{&v,0x400u+31u*16u,unsigned(side)};
            for(unsigned i=0;i<15;++i){
                edge.original[i]=machine.Read16(0x1d8ab0u+2*i)&0xfffu;
                edge.alternate[i]=machine.Read16(0x1d8af0u+2*i)&0xfffu;
            }
            const cps2recomp::EdgePalette::Bind bind(edge);
            v.RenderLine(line,destination);
        }else v.RenderLine(line,destination);
    }
    if(!hasHud)return;
    // Only the perforated part of a live gauge needs an object-free
    // background. Use the current stage registers and parallax, before
    // switching to the 384-dot HUD render. Keep the two games independent.
    const bool wide12=game.wideGameplay()&&(alpha1||alpha2Family);
    const bool lifeGrid=wide12&&line>=19&&line<=(alpha1?28:24);
    const bool powerGrid=wide12&&(alpha1?(line>=208&&line<=213):(line>=211&&line<=215));
    std::array<uint32_t,wideWidth> scenery;
    if(lifeGrid||powerGrid){
        v.layerMask&=~1u;
        v.RenderLine(line,scenery.data());
    }
    // Mark HUD pixels in the complete original composition so foreground
    // layers and other objects retain their original visibility/priority.
    // Keep the connected life-bar grid centered while the super meter strips
    // move outward with their fills, level indicators and lettering.
    v.wide={};v.tileOverride=restore.tile;v.layerMask=restore.layers;v.markObjects=true;v.markLayers=alpha1?2u:0u;v.panelObject=markedHud;
    v.placeObject=[=](uint32_t tile,uint16_t attr,int &x,int &y){currentHudObject=isHud(tile,attr,x,y);return true;};
    const bool alpha3Hud=Alpha3Presentation(game.data());
    const bool wide=game.wideGameplay();
    const bool lower=line>=meterFirstRow;
    const unsigned battleStep=machine.Read16(0xff800c);
    const bool arcadeLayout=wide && game.data().isAlpha3();
    if((hyperLayout||arcadeLayout)&&line<hyper_max_hud::rows){
        auto *panelRow=panelPixels.data()+line*wideWidth;
        const auto nativePlacement=v.placeObject;
        DrawHyperHealth(v,line,wide,game.data().hyperMax||arcadeLayout,arcadeLayout,panelRow,authenticHealth+line*sourceWidth);
        v.markLayers=0;
        v.panelObject=markedHud;
        if(wide){
            v.wide.side=wideSide;
            v.placeObject=[=](uint32_t tile,uint16_t attr,int &x,int &y){
                // The original gauge puts dummy number cells behind its fill.
                // Never re-paint those over the projected bar.
                if(arcadeLayout && tile==0x16c00u && ((attr&31)==27||(attr&31)==28))
                    return false;
                const uint32_t hudTile=tile+(arcadeLayout?0x52400u:0u);
                currentHudObject=isHud(tile,attr,x,y)&&!hyper_max_hud::healthStrip(hudTile,attr);
                if(!currentHudObject)return false;
                const int nativeX=NativeObjectX(x,attr,regX);
                const int top=((y+16-((attr&0x80)?0:regY))&0x3ff)-16;
                // Names and portraits travel with the outward end of each bar.
                if(top<24&&(hyper_max_hud::nameGlyph(hudTile,attr)||
                   ((nativeX<48||nativeX>=320)&&((attr&31)<0x15||(attr&31)==0x16))))
                    x+=nativeX<sourceWidth/2?-wideSide:wideSide;
                return true;
            };
            std::array<uint32_t,wideWidth> row;
            v.RenderLine(line,row.data());
            for(int x=0;x<wideWidth;++x)if(row[x]&0x40000000u)panelRow[x]=row[x];
            return;
        }
        v.layerMask=restore.layers;
        v.placeObject=nativePlacement;
    }
    const bool extendedAnnouncement=alpha3Hud&&wide&&(battleStep==4||battleStep==8||hasKO);
    if((alpha3Hud&&lower)||extendedAnnouncement){
        // ROUND and KO are palette 30 throughout their animation. Place the
        // lower HUD while its sprites are still separate so the notices keep
        // their screen coordinates and draw over the meters in list order.
        v.wide.side=wideSide;
        if(lower)v.layerMask=1;
        if(extendedAnnouncement){
            v.wide.ribbon=game.data().hyper?alpha3_scene::announcementRibbon<0x69600>:
                game.data().upper?alpha3_scene::announcementRibbon<0x6a200>:alpha3_scene::announcementRibbon<0x17200>;
            if(battleStep==4&&line>=68&&line<156)v.wide.repeatPanelEdge=alpha3_scene::announcementBandEdge;
        }
        v.placeObject=[=](uint32_t tile,uint16_t attr,int &x,int &y){
            const int nativeX=NativeObjectX(x,attr,regX);
            // The native moving row already supplies cells past both original
            // edges. They win object priority over the six-cell continuation.
            // Keep their HUD marks through the whole viewport, including the
            // cell at -16. Other graphics (including the large K/O) keep
            // their own visibility and positioning rules.
            const bool koCell=hasKO && knockoutCell(tile,attr);
            currentHudObject=koCell || (nativeX>-16&&nativeX<sourceWidth&&isHud(tile,attr,x,y));
            if(!lower)return true;
            if(!currentHudObject)return false;
            if(wide&&(attr&31)!=alpha3AnnouncementPalette)
                x+=nativeX<sourceWidth/2?-side:side;
            return true;
        };
        const bool shadeMeters=(game.data().hyperMax||arcadeLayout)&&wide&&lower;
        if(shadeMeters){
            using cps2recomp::native_video::panelPenMask;
            v.markLayers=panelPenMask((1u<<8)|(1u<<9)|(1u<<11)|(1u<<12)|(1u<<13));
            v.panelObject=arcadeLayout ? +[](uint32_t t,uint16_t a){return hyperMaxPowerFillObject(t+0x52400u,a);} : hyperMaxPowerFillObject;
        }
        std::array<uint32_t,wideWidth> lowerHud;
        v.RenderLine(line,lowerHud.data());
        const unsigned leftIsm=shadeMeters?machine.Read8(0xff8533):0u;
        const unsigned rightIsm=shadeMeters?machine.Read8(0xff8933):0u;
        const unsigned leftFighter=shadeMeters?machine.Read8(0xff8503):0u;
        const unsigned rightFighter=shadeMeters?machine.Read8(0xff8903):0u;
        for(int x=0;x<wideWidth;++x){
            uint32_t pixel=lowerHud[x];
            if(shadeMeters){
                if(!(pixel&0x80000000u))continue;
                constexpr auto penTag=cps2recomp::native_video::kPanelPenPixel;
                if(pixel&penTag){
                    const bool left=x<wideWidth/2;
                    pixel=shadeHyperMaxPowerFill(pixel,left?leftIsm:rightIsm,left?leftFighter:rightFighter,line);
                }
                pixel=(pixel&~penTag)|0x40000000u;
            }
            if(pixel&0x40000000u)panelPixels[line*wideWidth+x]=pixel;
        }
        return;
    }
    if((protectSuperMeters(game.data())&&line>=meterFirstRow)||(wide12&&line<64)){
        // Foreground actors can mask HUD ink in the 384-dot render and
        // carry that silhouette into a different corner when repositioned.
        // Isolate the native meter ink before shadows and fighters can cover
        // it. Both display modes composite this same raster-time overlay.
        v.layerMask=alpha1?(line<64?3u:2u):1u;
        v.placeObject=[=](uint32_t tile,uint16_t attr,int &x,int &y){
            currentHudObject=isHud(tile,attr,x,y);return currentHudObject;
        };
    }
    std::array<uint32_t,384> row;
    v.RenderLine(line,row.data());
    if(alpha1&&wide&&line>=16&&line<64){
        // The first Alpha has a 32-dot portrait followed by a 144-dot
        // life strip. Preserve the endcaps, names, round icons and timer.
        for(int dst=0;dst<512;++dst){
            const int edge=std::min(dst,511-dst);
            int u=edge-64;
            if(line<31){
                // Scale the health position in complete two-dot cells.
                // Adjacent columns retain opposite original grid phases.
                if(edge<32)u=edge;
                else if(edge<240)u=32+2*(((edge-32)/2*72+36)/104)+(edge&1);
            }
            // The nameplate begins on row 31. Its sloping end is the
            // last eight columns of the original plate (96..103).
            else if(edge<168)u=edge<104?edge:-1;
            if(u<0)continue;
            const auto px=row[dst<256?u:383-u];
            if(px&0x40000000)panelPixels[line*wideWidth+dst]=px;
            else if(lifeGrid&&edge>=32&&edge<240&&
                    (row[(dst<256?u:383-u)^1]&0x40000000u))
                destination[dst]=scenery[dst];
        }
        return;
    }
    if(powerGrid||lifeGrid){
        // A transparent dot belongs to the grid only if its companion
        // is real HUD ink. A hidden meter must not cut a hole in the stage.
        const int begin=lifeGrid?16:(alpha1?32:28);
        for(int x=begin;x<begin+144;++x){
            for(int src:{x,383-x}){
                if(!(row[src]&0x40000000u)&&(row[src^1]&0x40000000u)){
                    const int dst=powerGrid?wideMeterColumn(src,side):src+wideSide;
                    destination[dst]=scenery[dst];
                }
            }
        }
    }
    for(int x=0;x<384;++x)if(row[x]&0x40000000){
        const int column=line>=meterFirstRow?wideMeterColumn(x,side):x+wideSide;
        auto pixel=row[x];
        if(lifeGrid&&(zero2alpha||gold)){
            // The two revisions use amber and violet inside their life bars.
            // Match Alpha 2 on those two HUD pens only. Preserve the moving
            // damage trail, transparent cells, border, flags and stage palette.
            const int edge=std::min(x,383-x);
            if(edge>=16&&edge<160){
                const auto ink=pixel&0xffffffu;
                if(ink==0x11ccffu)pixel=(pixel&0xff000000u)|0x00ffffu;
                else if(ink==0x990044u)pixel=(pixel&0xff000000u)|0x0000ccu;
            }
        }
        panelPixels[line*wideWidth+column]=pixel;
    }
}
// HYPER's non-battle screens use the same original tile maps and object list.
// Draw their full raster at the original scanline rather than centering a
// completed 384-column image in an unrelated presentation backdrop.
static int Alpha3VersusWing(unsigned palette){
    if(palette<=3||palette==12||palette==27)return -1;
    if(palette<=7||palette==13||palette==28)return 1;
    return 0;
}
static bool Alpha3VersusWipe(uint32_t tile,uint16_t attr){
    // Include both diagonal banks and the crossing tips in the X, A and V mattes.
    // The separately animated title letters keep their native size.
    return (attr&31)==30 && (tile==0x69010 || tile==0x69080 ||
        (tile>=0x6d4f5 && tile<=0x6d508) || tile==0x6a5a0 || (tile>=0x6d577 && tile<=0x6d57c) ||
        (tile>=0x6d78a && tile<=0x6d79c) || (tile>=0x6d805 && tile<=0x6d80c));
}
static bool ArcadeVersusWipe(uint32_t tile,uint16_t attr){
    // These arcade tiles match the solid, diagonal and dot cells in Upper's matte.
    return (attr&31)==30 && (tile==0x16c10 || tile==0x16c80 ||
        (tile>=0x1da62&&tile<=0x1da75) || tile==0x181a0 || (tile>=0x1dae5&&tile<=0x1daea) ||
        (tile>=0x1dcf9&&tile<=0x1dd0b) || (tile>=0x1dd74&&tile<=0x1dd7b));
}
static bool ParkedVersusTile(unsigned palette,int nativeX){
    // MAX keeps the title tiles parked outside the 384-dot canvas until the
    // logo is revealed. The widened matte and the settled title use their
    // own measurements. Published Anthology object entries are 16-dot tiles.
    return palette==30&&(nativeX<=-16||nativeX>=sourceWidth);
}
// During the dissolve the board switches from the solid letter to
// seven dither banks. Use the MAX quads and alpha values over the live
// stage. Native title art and the VS portraits keep their own transforms.
static void DrawIsmLine(cps2recomp::Machine &m,int row,uint32_t *dest,bool arcade){
    auto &v=m.video;
    auto place=v.placeObject;
    const bool keeps=v.placeObjectKeepsY;
    int opacity=0;
    v.placeObjectKeepsY=false;
    v.placeObject=[&](uint32_t t,uint16_t a,int& x,int& y){
        if((a&31)==30){
            if(int fade=max_ism::alpha(t,arcade))opacity=fade;
        }
        return place(t,a,x,y);
    };
    v.RenderLine(row,dest);
    v.placeObjectKeepsY=keeps;
    if(opacity){
        v.placeObject=[&](uint32_t t,uint16_t a,int& x,int& y){
            return (a&31)!=30 && place(t,a,x,y);
        };
        v.RenderLine(row,dest);
        max_ism::blend(dest,row,m.Read8(0xff8533),opacity);
    }
    v.placeObject=std::move(place);
}
static bool DrawHyperMenuLine(NativeGame &game,SceneFrame &frame,int row) {
    auto &m=game.machine();auto &v=m.video;
    // Machine draws the source row before notifying this raster observer.
    // PictureWidth is the frame's latched stride, independent of v.wide.
    const int sourceStride=m.PictureWidth();
    const auto *source=m.Picture()+row*sourceStride+(sourceStride-sourceWidth)/2;
    const auto previous=v.wide;
    auto previousTile=v.tileOverride;
    struct Restore {
        cps2recomp::Video &v;
        cps2recomp::Video::Wide wide;
        decltype(v.tileOverride) tile;
        decltype(v.placeObject) place;
        unsigned layers;bool marks,keepsY;
        ~Restore(){v.wide=wide;v.tileOverride=std::move(tile);v.placeObject=std::move(place);
            v.layerMask=layers;v.markObjects=marks;v.placeObjectKeepsY=keepsY;}
    } restore{v,previous,std::move(previousTile),v.placeObject,v.layerMask,v.markObjects,v.placeObjectKeepsY};
    std::array<uint16_t,3> zero;
    for(unsigned plane=0;plane<3;++plane)
        zero[plane]=game.resourceMap().PlaneCodeForRender(plane,0);
    const auto blank=game.data().transparentTiles;
    v.wide={};v.wide.side=wideSide;
    v.tileOverride=[=](int plane,int,int,int x,uint16_t &code,uint16_t &attr){
        // A tile can straddle the original picture's edge during a scroll.
        // Keep that complete tile so suppressing an unused outer cell never
        // changes the original center's edge pixels.
        if((x+(8<<plane)<=wideSide||x>=wideSide+sourceWidth)&&!attr&&code==zero[plane]){
            code=blank[plane];return true;
        }
        return false;
    };
    const bool selection=game.machine().Read16(0xff8000)==2&&game.machine().Read16(0xff8004)==2;
    const bool versus=m.Read16(0xff8000)==2&&m.Read16(0xff8004)==4&&m.Read16(0xff8008)==4;
    const bool wipe=versus&&m.Read16(0xff800c)>=2;
    if(wipe)v.wide.coverObject=Alpha3VersusWipe;
    if(selection)v.wide.ribbon=alpha3_scene::ribbon<alpha3_scene::Art::Hyper>;
    const int regX=m.objectRegs[4];
    bool shifted=false;
    if(selection||versus){
        v.placeObjectKeepsY=true;
        v.placeObject=[&](uint32_t tile,uint16_t attr,int &x,int &){
            const unsigned palette = attr & 31;
            const int nativeX=NativeObjectX(x,attr,regX);
            if(wipe&&ParkedVersusTile(palette,nativeX))return false;
            const int offset=versus?Alpha3VersusWing(palette)*wideSide:
                alpha3_scene::selectionShift(alpha3_scene::Art::Hyper,tile,palette,nativeX,wideSide);
            x+=offset;
            shifted|=offset!=0;
            return true;
        };
    }
    auto *dest=frame.pixels.data()+row*wideWidth;
    if(wipe&&m.Read16(0xff800c)==4)DrawIsmLine(m,row,dest,false);
    else v.RenderLine(row,dest);
    const unsigned main=m.Read16(0xff8000);
    if(main==4||main==6){
        std::fill_n(dest,wideSide,source[0]);
        std::fill_n(dest+wideSide+sourceWidth,wideSide,source[sourceWidth-1]);
    }
    return shifted;
}
// Alpha's own original maps and objects. Raster-time placement keeps palette
// fades and row scroll intact; none of the presentation edits touch game RAM.
static bool DrawAlphaMenuLine(NativeGame &game,SceneFrame &frame,int row) {
    auto &m=game.machine();auto &v=m.video;
    struct Restore {
        cps2recomp::Video &v;decltype(v.wide) wide;
        decltype(v.tileOverride) tile;decltype(v.placeObject) place;
        unsigned layers,marks;bool objects,front,keepsY;
        decltype(v.panelObject) predicate;
        ~Restore(){v.wide=wide;v.tileOverride=std::move(tile);v.placeObject=std::move(place);
            v.layerMask=layers;v.markLayers=marks;v.markObjects=objects;
            v.markFront=front;v.placeObjectKeepsY=keepsY;v.panelObject=predicate;}
    } restore{v,v.wide,v.tileOverride,v.placeObject,v.layerMask,v.markLayers,
              v.markObjects,v.markFront,v.placeObjectKeepsY,v.panelObject};
    const unsigned main=m.Read16(0xff8000),step=m.Read16(0xff8004),part=m.Read16(0xff8008);
    const bool cinematic=(main==0x10||main==0x28)&&(step==0||step==4||step==8||step==10);
    const bool attractTitle=(main==0x10||main==0x28)&&step==12;
    const bool title=attractTitle||(main==4&&step==0)||main==0x12||main==0x2a;
    // The opening Z wipe is on scroll 1. Extend its native edge cells
    // into the added columns until the title wallpaper fills the plate.
    const bool titleReveal=attractTitle&&part==2&&m.Read16(0xff800c)<=4;
    const bool ranking=((main==0x14||main==0x2c)&&step==0)||(main==2&&step==14)||
        main==0x16||main==0x2e;
    const bool selection=main==2&&step==2;
    const bool versus=main==2&&step==4&&part==2;
    const bool resultMask=main==2&&((step==4&&part==6)||step==6||step==8);
    const bool fillLeft=title||(cinematic&&step==8);
    const bool fillRight=title;
    std::array<uint16_t,3> zero;
    for(unsigned p=0;p<3;++p)zero[p]=game.resourceMap().PlaneCodeForRender(p,0);
    const auto blank=game.data().transparentTiles;
    v.wide={};v.wide.side=wideSide;
    const int camera=m.Read16(0xff82a2),lo=m.Read16(0xff82c4),hi=m.Read16(0xff82c6);
    const bool world=(versus||resultMask)&&hi>=lo+96&&camera>=lo&&camera<=hi;
    const unsigned stage=m.Read16(0xffae00)/2;
    const auto view=stage_view::alphaView(stage,camera,lo,hi);
    if(world){v.wide.scroll[1]=view.background;v.wide.scroll[2]=view.far;}
    if(cinematic&&step==10)v.wide.scroll[2]=-wideSide;
    if(ranking)v.wide.scroll[1]=v.wide.scroll[2]=-wideSide;
    v.tileOverride=[&,zero,blank](int plane,int column,int tileRow,int x,uint16_t &code,uint16_t &attr){
        if((cinematic||resultMask||versus||titleReveal)&&plane==0){
            // Keep the original first/last two8-dot cells' parity: scroll1
            // stores paired halves of16-dot strips. Only the added margins
            // consume these cells, so masks retain their original timing.
            const unsigned scroll=m.cpsA[6],first=((64u+scroll)&511u)>>3;
            const unsigned last=((64u+scroll+383u)&511u)>>3;
            const unsigned col=x<wideSide?(first+((unsigned(column)-first)&1u))&63u:
                (last-((last-unsigned(column))&1u))&63u;
            const unsigned index=(tileRow&31)+(col<<5)+((tileRow&32)<<6);
            const unsigned base=(unsigned(m.cpsA[1])*256)&~0x3fffu&0x3ffffu;
            if(base+index*4+3<m.videoRam.size()){
                const auto *p=m.videoRam.data()+base+index*4;
                code=(unsigned(p[0])<<8)|p[1];attr=(unsigned(p[2])<<8)|p[3];
                if(!attr&&code==zero[plane])code=blank[plane];
                return true;
            }
        }
        if(!attr&&code==zero[plane]){code=blank[plane];return true;}
        return false;
    };
    bool shifted=false;
    const int regX=m.objectRegs[4];
    v.placeObjectKeepsY=true;
    v.placeObject=[&](uint32_t tile,uint16_t attr,int &x,int &){
        const unsigned palette=attr&31;
        if(world&&(palette==0x18||palette==0x19))x+=view.background;
        const bool portrait=(tile>=0x1d400&&tile<0x1e400)||
            (tile>=0x1ec13&&tile<=0x1ec18)||(tile>=0x1f139&&tile<=0x1f166);
        const bool fighter=palette<16&&tile<0x1b000;
        const bool name=palette==0x12&&tile>=0x1c100&&tile<0x1c1e0;
        const bool shadow=palette==31&&tile>=0x1b7a0&&tile<0x1b7b0;
        const bool modeBox=((palette==12||palette==13)&&tile>=0x1c25f&&tile<=0x1c29f)||
            ((palette==12||palette==13)&&tile>=0x1c2d9&&tile<=0x1c2fe)||
            ((palette==8||palette==10)&&tile==0x1c261);
        const bool versusName=palette==0x12&&tile>=0x1c1d0&&tile<0x1c1f0;
        if((selection&&(portrait||fighter||name||shadow||modeBox))||
           (versus&&(portrait||versusName))){
            const int px=((x+((attr&128)?regX:0)+64-regX)&1023)-64;
            x+=px<192?-wideSide:wideSide;shifted=true;
        }
        return true;
    };
    std::array<uint32_t,sourceWidth> background{};
    if(fillLeft||fillRight){
        const auto wide=v.wide;const unsigned layers=v.layerMask;
        v.wide={};v.layerMask=8;v.RenderLine(row,background.data());
        v.wide=wide;v.layerMask=layers;
        // Protect every original foreground screen and object, including logo
        // cells animating into the new margins. Only the abstract background
        // plate receives the per-row extension; no sprite is stretched.
        v.markObjects=true;v.markLayers=6;v.markFront=false;
        v.panelObject=[](uint32_t,uint16_t){return true;};
    }
    auto *dest=frame.pixels.data()+row*wideWidth;v.RenderLine(row,dest);
    if(fillLeft||fillRight){
        for(int x=0;x<wideWidth;++x){
            if(!(dest[x]&0x80000000u)){
                if(fillLeft&&x<wideSide)dest[x]=background.front();
                if(fillRight&&x>=wideSide+sourceWidth)dest[x]=background.back();
            }
            dest[x]&=0xffffffu;
        }
    }
    return shifted;
}
// Gold's native non-battle maps already contain the wider scenery. Keep its
// own bank/palette contract separate from Alpha and the other Alpha2 boards.
// Read a wallpaper tile from the game's own third-plane title page.
static void ReadTitleWallpaper(const cps2recomp::Machine &m,int column,int row,
                               uint16_t &code,uint16_t &attr) {
    const unsigned index=(row&7)+((unsigned(column)&63u)<<3)+((row&56)<<6);
    const unsigned base=(unsigned(m.cpsA[3])*256)&~0x3fffu&0x3ffffu;
    const auto *p=m.videoRam.data()+base+index*4;
    code=(unsigned(p[0])<<8)|p[1];attr=(unsigned(p[2])<<8)|p[3];
}

// During the final close-up and flash, the original raster masks the
// previous shot. Continue the live plate underneath the widened objects.
static bool Alpha2FinalePlate(cps2recomp::Machine &m,unsigned main,unsigned sub) {
    if(!InOpening(main)||sub!=12)return false;
    const unsigned phase=m.Read16(0xff8008);
    return (m.Read8(0xff800e)==0x8a||m.Read8(0xff800f)==0x8a)||phase==10||phase==12;
}

static void ContinueFinalePlate(cps2recomp::Machine &m,int row,uint32_t *dest) {
    auto &v=m.video;
    if(m.Read16(0xff8008)==0){
        const int stride=m.PictureWidth();
        const auto *original=m.Picture()+row*stride+(stride-sourceWidth)/2;
        std::fill_n(dest,wideSide,original[0]);
        std::fill_n(dest+wideSide+sourceWidth,wideSide,original[sourceWidth-1]);
        for(int x=wideSide;x<wideSide+sourceWidth;++x)dest[x]&=0xffffffu;
        return;
    }
    std::array<uint32_t,sourceWidth> plate;
    const auto wide=v.wide;
    const unsigned layers=v.layerMask;
    v.wide={};
    v.layerMask=layers&~1u;
    v.RenderLine(row,plate.data());
    v.wide=wide;
    v.layerMask=layers;
    for(int x=0;x<wideWidth;++x){
        if(!(dest[x]&0x80000000u)){
            if(x<wideSide)dest[x]=plate.front();
            if(x>=wideSide+sourceWidth)dest[x]=plate.back();
        }
        dest[x]&=0xffffffu;
    }
}

static int TitleWallpaperColumn(const cps2recomp::Machine &m,int column,bool originalWidth) {
    if(!originalWidth)return column&15;
    const int first=((64u+m.cpsA[10])&2047u)>>5;
    const int offset=((column-first+32)&63)-32;
    return first+(offset%12+12)%12;
}

static void ContinueTitleMatte(uint32_t *line) {
    const auto *center=line+wideSide;
    const uint32_t color=center[0];
    const unsigned gray=color&0xff;
    if((color&0xffffff)!=gray*0x010101u)return;
    const auto same=[color](uint32_t pixel){return pixel==color;};
    // The wipe reveals a full horizontal row. A solid native matte must
    // cover the added columns even when the wallpaper map behind it is live.
    constexpr int edgeSample=16;
    if(std::all_of(center,center+edgeSample,same)&&
       std::all_of(center+sourceWidth-edgeSample,center+sourceWidth,same)){
        std::fill_n(line,wideSide,color);
        std::fill_n(line+wideSide+sourceWidth,wideSide,color);
    }
}

static bool DrawAlpha2MenuLine(NativeGame &game,SceneFrame &frame,int row) {
    auto &m=game.machine();auto &v=m.video;
    struct Restore {
        cps2recomp::Video &v;decltype(v.wide) wide;
        decltype(v.tileOverride) tile;decltype(v.placeObject) place;bool keepsY;
        unsigned layers,marks;bool objects;decltype(v.panelObject) predicate;bool previousHud;
        ~Restore(){v.wide=wide;v.tileOverride=std::move(tile);v.placeObject=std::move(place);v.placeObjectKeepsY=keepsY;
            v.layerMask=layers;v.markLayers=marks;v.markObjects=objects;v.panelObject=predicate;currentHudObject=previousHud;}
    } restore{v,v.wide,v.tileOverride,v.placeObject,v.placeObjectKeepsY,
              v.layerMask,v.markLayers,v.markObjects,v.panelObject,currentHudObject};
    const unsigned main=m.Read16(0xff8000),step=m.Read16(0xff8004),part=m.Read16(0xff8008);
    // The two earlier Alpha 2 boards use the same roles with different
    // graphics banks. Translate identifiers for classification only.
    const bool gold=game.data().gold;
    // Keep the selection artwork at its previous anchors during the
    // confirmation flash and the final selection picture in the VS loader.
    const bool selectTail=main==2&&((step==2&&part==12)||
        (step==4&&(part==0||(part==2&&m.Read16(0xff800c)==0))));
    const bool selection=selectTail||(main==2&&step==2&&part<=4);
    const bool versus=main==2&&step==4&&part==2;
    const bool fire=main==0x10&&step==0&&part>=6;
    const bool band=main==0x10&&step==2&&part>=4;
    const bool title=main==4||((main==0x10||main==0x28)&&step==14);
    const bool continuing=main==2&&step==6;
    const bool preReveal=main==0x10&&step==0&&part<6;
    const bool finalePlate=Alpha2FinalePlate(m,main,step);
    const auto blank=game.data().transparentTiles;
    v.wide={};v.wide.side=wideSide;
    if(band){
        // The stripe plate is a complete512-dot painting. Anchor its left
        // edge at0 instead of exposing the cleared map after column15.
        v.wide.scroll[2]=m.cpsA[10]&2047;
        // The portrait panorama's original raster origin travels193..576.
        // Keep the widened window within its1024-dot painting:193..512.
        // Spread the64-dot reduction over its entire native1..384 motion.
        const int progress=std::clamp(int(int16_t(m.cpsA[8])),1,384)-1;
        v.wide.scroll[1]=progress*wideSide/383;
    }
    v.tileOverride=[&,blank](int plane,int column,int tileRow,int x,uint16_t &code,uint16_t &attr){
        // The fire plate is a512-dot cyclic texture. Its converted map has
        // unused cells before its first column. Read the matching original
        // texture column in the added wing, leaving all384 original dots alone.
        if(fire&&plane==1){
            // The original map paints columns0..31. Use the supplied raster
            // column, which already includes the native per-row scroll.
            const unsigned col=unsigned(column)&31u;
            const unsigned index=(tileRow&15)+(col<<4)+((tileRow&48)<<6);
            const unsigned base=(unsigned(m.cpsA[2])*256)&~0x3fffu&0x3ffffu;
            const auto *p=m.videoRam.data()+base+index*4;
            code=(unsigned(p[0])<<8)|p[1];attr=(unsigned(p[2])<<8)|p[3];
        }
        // The flash is Gold's32-dot third scroll screen; scroll1 still
        // caches the previous clouds outside the native384-dot picture.
        const bool flash=main==0x10&&step==10&&part>=8;
        if(flash&&plane==0){code=blank[plane];return true;}
        if(flash&&plane==2){
            const unsigned first=((64u+m.cpsA[10])&2047u)>>5;
            const unsigned last=((64u+m.cpsA[10]+383u)&2047u)>>5;
            const unsigned col=x<wideSide?first:last;
            const unsigned index=(tileRow&7)+(col<<3)+((tileRow&56)<<6);
            const unsigned base=(unsigned(m.cpsA[3])*256)&~0x3fffu&0x3ffffu;
            const auto *p=m.videoRam.data()+base+index*4;
            code=(unsigned(p[0])<<8)|p[1];attr=(unsigned(p[2])<<8)|p[3];
            return true;
        }
        // The title's native wallpaper occupies the first512-dot page;
        // its untouched register phase wraps into cleared cells before it.
        if(title&&plane==2){
            ReadTitleWallpaper(m,TitleWallpaperColumn(m,column,InOpening(main)&&part>=8),tileRow,code,attr);
            return true;
        }
        return fire&&plane==1;
    };
    // Selection has a distinct palette-26 wipe. Project only those
    // cells, leaving the grid, preview characters and portraits untouched.
    if(selectTail){
        if(gold)v.wide.coverObject=+[](uint32_t tile,uint16_t attr){
            return (attr&31u)==26u&&tile>=0x20000u&&tile<0x22600u;
        };
        else v.wide.coverObject=+[](uint32_t tile,uint16_t attr){
            return (attr&31u)==26u&&tile>=0x18000u&&tile<0x1a600u;
        };
    }
    // Gold's Z wipe is a set of palette27 object cells, including its
    // diagonal edges. Project that complete mask across the wide viewport;
    // the separately banked portrait shadows keep their own native scale.
    if(versus&&m.Read16(0xff800c)>=2){
        if(gold)v.wide.coverObject=+[](uint32_t tile,uint16_t attr){
            return (attr&31u)==27u&&!(tile>=0x6a3aau&&tile<=0x6a3efu);
        };
        else v.wide.coverObject=+[](uint32_t tile,uint16_t attr){
            return (attr&31u)==27u&&!(tile>=0x6c7aau&&tile<=0x6c7efu);
        };
    }
    bool shifted=false;const int regX=m.objectRegs[4];
    v.placeObjectKeepsY=true;
    v.placeObject=[&](uint32_t tile,uint16_t attr,int &x,int &){
        const unsigned palette=attr&31;
        if(!gold){
            if(tile>=0x6b600u&&tile<0x6d400u)tile-=0x2400u;
            else if(tile>=0x18000u&&tile<0x1e740u)tile+=0x8000u;
        }
        // Cammy is Gold's added f531 actor bank and separate e529 portrait/name art.
        const bool portrait=(tile>=0x698f0&&tile<0x6a3aa)||(tile>=0x6eac0&&tile<0x6eb40);
        // Preview actors retain player palettes0/1. The same f531 tile bank
        // holds fixed roster icons on palettes8..25; those stay in the grid.
        const bool fighter=(tile<0x17030||(tile>=0x20000&&tile<0x26740))&&palette<=1&&!(tile>=0x16a60&&tile<0x16a70);
        // Complete original P1/P2 label banks, including M.Bison's last
        // three P2 tiles. EX/Evil variants choose their own label palettes.
        const bool name=(tile>=0x69461&&tile<0x69614)||(tile>=0x6aea6&&tile<0x6aeac);
        const bool shadow=tile>=0x16a60&&tile<0x16a70;
        const bool versusName=palette==12&&tile>=0x22800&&tile<0x22900;
        const bool versusShadow=palette==0x1b&&tile>=0x6a3aa&&tile<=0x6a3ef;
        int wing=0;
        if(selection&&(portrait||fighter||name||shadow)){
            const int px=((x+((attr&128)?regX:0)+64-regX)&1023)-64;
            wing=fighter&&palette==0?-1:fighter&&palette==1?1:px<192?-1:1;
        }else if(versus&&portrait){
            // VS portraits have separate three-palette player blocks. Use
            // their group, so tiles crossing the center never split apart.
            wing=palette>=13&&palette<=15?-1:palette>=18&&palette<=20?1:0;
        }else if(versus&&(versusName||versusShadow)){
            const int px=((x+((attr&128)?regX:0)+64-regX)&1023)-64;
            wing=px<192?-1:1;
        }
        if(wing){x+=wing*wideSide;shifted=true;}
        return true;
    };
    const bool repeat=fire||band;
    // Gold draws two144-dot flame panels240 dots apart, with the
    // dragon between them. Continue the opposite edge of that original
    //384-dot field; do not mistake the dragon's central96 dots for flames.
    // The montage's native border strips have a separate96-dot period.
    auto repeated=[=](uint32_t tile,uint16_t attr){
        return fire?((attr&31)==0&&(tile==0x2043b||tile==0x2066f||
                    (tile>=0x246e0&&tile<0x248af))):
            band&&((attr&31)==30)&&((tile>=0x6ac54&&tile<=0x6ac59)||
                                      (tile>=0x6ac6a&&tile<=0x6ac6f));
    };
    if(repeat){
        // Protect complete native foreground objects while adding the periodic
        // strips below them. The full pass keeps the original priority.
        v.markObjects=true;v.markLayers=0;
        v.panelObject=[](uint32_t,uint16_t){return currentHudObject;};
        const auto place=v.placeObject;
        v.placeObject=[&,place](uint32_t tile,uint16_t attr,int&x,int&y){
            currentHudObject=!repeated(tile,attr);return place(tile,attr,x,y);
        };
    }
    std::array<uint32_t,384> edgeBackground;
    if(continuing||preReveal){
        const auto wide=v.wide;const unsigned layers=v.layerMask;
        v.wide={};v.layerMask=continuing?4:14;v.RenderLine(row,edgeBackground.data());
        v.wide=wide;v.layerMask=layers;
        v.markObjects=true;v.markLayers=continuing?10:0;
        v.panelObject=[](uint32_t,uint16_t){return true;};
    }
    if(finalePlate){
        v.markObjects=true;v.markLayers=0;
        v.panelObject=[](uint32_t,uint16_t){return true;};
    }
    auto *dest=frame.pixels.data()+row*wideWidth;v.RenderLine(row,dest);
    if(finalePlate)ContinueFinalePlate(m,row,dest);
    if(title&&InOpening(main))ContinueTitleMatte(dest);
    if(continuing||preReveal){
        for(int x=0;x<wideWidth;++x){
            if(!(dest[x]&0x80000000u)){
                if(x<wideSide)dest[x]=edgeBackground.front();
                if(x>=wideSide+sourceWidth)dest[x]=edgeBackground.back();
            }
            dest[x]&=0xffffffu;
        }
    }
    if(repeat){
        std::array<uint32_t,384> strip;
        v.wide={};v.layerMask=1;v.markObjects=true;v.markLayers=0;
        v.panelObject=[](uint32_t,uint16_t){return true;};
        v.placeObject=[=](uint32_t tile,uint16_t attr,int&,int&){return repeated(tile,attr);};
        v.RenderLine(row,strip.data());
        const int period=fire?384:96;
        for(int x=0;x<wideWidth;++x){
            if((x<wideSide||x>=wideSide+sourceWidth)&&!(dest[x]&0x40000000u)){
                const int source=(x-wideSide+period)%period;
                if(strip[source]&0x40000000u)dest[x]=strip[source]&0xffffffu;
            }
            dest[x]&=0xffffffu;
        }
    }
    return shifted;
}
// These boards retain their own 512-dot tile maps even when the legacy
// presentation copied only the center 384 dots. Read the actual outer cells
// from the live palette and scroll phase; blank cache cells are transparent.
static void DrawNativeMenuLine(NativeGame &game,SceneFrame &frame,int row) {
    auto &m=game.machine();auto &v=m.video;
    const auto &data=game.data();
    const unsigned main=m.Read16(0xff8000),sub=m.Read16(0xff8004);
    const bool alpha2Title=data.alpha2Family()&&
        (main==4||((main==0x10||main==0x28)&&sub==14));
    const bool alpha3Family=data.isAlpha3()||data.upper;
    const unsigned cue=m.Read8(0xff800b);
    const bool alpha3AttractTitle=InOpening(main)&&
        (sub==4||(sub==2&&(cue==56||Alpha3TitleReveal(cue,m.Read8(0xff8017))))||
         (main==0x28&&m.Read16(0xff8006)==0&&sub<=4));
    const bool alpha3Title=alpha3Family&&((main==4&&sub==0)||alpha3AttractTitle);
    const bool finalePlate=data.alpha2Family()&&Alpha2FinalePlate(m,main,sub);
    const unsigned part=m.Read16(0xff8008),detail=m.Read16(0xff800c);
    const bool gemTitle=data.gemfighter&&(main==4||main==0x36||main==0x38||main==0x1a||
        (main==0x18&&detail>=0x50));
    const bool gemVersus=data.gemfighter&&main==2&&sub==4&&part==2;
    const bool gemWipe=gemVersus&&detail>=0x0a&&detail<=0x0c;
    const bool gemMatchPlate=data.gemfighter&&(gemVersus||
        (main==2&&(sub==2||sub==8))||main==8||main==0x24||main==0x42);
    const bool alpha3Versus=alpha3Family&&main==2&&sub==4&&part==4;
    const bool alpha3Wipe=alpha3Versus&&detail>=2;
    const auto art=data.upper?alpha3_scene::Art::Upper:alpha3_scene::Art::Arcade;
    const bool selection=alpha3Family&&main==2&&sub==2;
    const bool map=alpha3Family&&main==2&&sub==4&&part==2&&detail==2;
    const bool profile=alpha3Family&&main==2&&sub==4&&part==2&&detail==0;
    const bool result=alpha3Family&&main==2&&((sub==4&&part==8)||sub==6);
    const bool gameOver=alpha3Family&&main==2&&sub==8;
    const uint32_t quoteTicker=data.upper?0x6a4ed:0x174ed;
    struct Restore {
        cps2recomp::Video &video;
        decltype(v.wide) wide;
        decltype(v.tileOverride) tile;
        decltype(v.placeObject) place;
        bool keepsY,markObjects;
        unsigned markLayers;
        decltype(v.panelObject) panelObject;
        ~Restore(){video.wide=wide;video.tileOverride=std::move(tile);
            video.placeObject=std::move(place);video.placeObjectKeepsY=keepsY;
            video.markObjects=markObjects;video.markLayers=markLayers;
            video.panelObject=panelObject;}
    } restore{v,v.wide,v.tileOverride,v.placeObject,v.placeObjectKeepsY,
              v.markObjects,v.markLayers,v.panelObject};
    std::array<uint16_t,3> zero;
    for(unsigned plane=0;plane<zero.size();++plane)
        zero[plane]=game.resourceMap().PlaneCodeForRender(plane,0);
    const auto &blank=game.data().transparentTiles;
    v.wide={};v.wide.side=wideSide;
    if(gemMatchPlate){
        // Use a centered crop of the menu backdrop underneath the original
        // portraits, lettering and other objects.
        v.wide.plateLayer=-1;
        v.wide.plateSourceWidth=sourceWidth;
        v.wide.plateBottom=sourceHeight/2;
    }else if(gemTitle){
        // Scroll 1's sky is painted for the original viewport. Anchor its
        // wider crop at the waterline so the far edge joins without a seam.
        v.wide.plateLayer=0;
        v.wide.plateSourceWidth=sourceWidth;
        v.wide.plateBottom=176;
    }
    v.tileOverride=[&](int plane,int column,int tileRow,int x,uint16_t &code,uint16_t &attr) {
        if(gemTitle&&plane==2){
            // Scroll 3 is the title's horizontally repeating water. The
            // logo and its oval use their own unscaled layers.
            ReadTitleWallpaper(m,TitleWallpaperColumn(m,column,true),tileRow,code,attr);
            return true;
        }
        if(alpha2Title&&plane==2){
            // Keep the filled 384-dot title page through the completed
            // logo. The unused outer cells do not participate in its wipe.
            const bool originalWidth=data.alpha2||
                (InOpening(main)&&m.Read16(0xff8008)>=8);
            ReadTitleWallpaper(m,TitleWallpaperColumn(m,column,originalWidth),tileRow,code,attr);
            return true;
        }
        if((x+(8<<plane)<=wideSide||x>=wideSide+sourceWidth)&&!attr&&code==zero[plane]){
            code=blank[plane];
            return true;
        }
        return false;
    };
    if(selection)v.wide.ribbon=data.upper?alpha3_scene::ribbon<alpha3_scene::Art::Upper>:
        alpha3_scene::ribbon<alpha3_scene::Art::Arcade>;
    if(profile||result)v.wide.repeatPanelEdge=alpha3_scene::profilePlateEdge;
    if(result)v.wide.coverObject=data.upper?
        +[](uint32_t tile,uint16_t attr){return alpha3_scene::resultMatte(tile,attr)||alpha3_scene::versusWipe(tile,attr);}:
        +[](uint32_t tile,uint16_t attr){return alpha3_scene::resultMatte(tile,attr)||ArcadeVersusWipe(tile,attr);};
    if(map){
        v.wide.ribbon=data.upper?alpha3_scene::mapTicker<0x6a160>:alpha3_scene::mapTicker<0x17160>;
        v.wide.repeatPanelEdge=data.upper?alpha3_scene::mapLineEdge<0x69fee>:alpha3_scene::mapLineEdge<0x16fee>;
    }
    if(gameOver)v.wide.repeatPanelEdge=data.upper?alpha3_scene::gameOverEdge<alpha3_scene::Art::Upper>:
        alpha3_scene::gameOverEdge<alpha3_scene::Art::Arcade>;
    if(alpha3Wipe)v.wide.coverObject=data.upper?alpha3_scene::versusWipe:ArcadeVersusWipe;
    if(alpha3Versus||selection||map||profile||result){
        // The Alpha3 boards store each VS portrait, name and ISM label in
        // a player palette block. Move each block as a unit over its own map.
        v.placeObjectKeepsY=true;
        const int regX=m.objectRegs[4];
        v.placeObject=[regX,art,alpha3Versus,alpha3Wipe,selection,map,profile,result,quoteTicker]
                      (uint32_t tile,uint16_t attr,int &x,int &){
            const unsigned palette=attr&31;
            const int nativeX=NativeObjectX(x,attr,regX);
            if(alpha3Wipe&&ParkedVersusTile(palette,nativeX))return false;
            if(alpha3Versus)x+=Alpha3VersusWing(palette)*wideSide;
            if(selection)x+=alpha3_scene::selectionShift(art,tile,palette,nativeX,wideSide);
            if((profile||result)&&alpha3_scene::profileSide(art,tile,palette))
                x+=nativeX<192?-wideSide:wideSide;
            if(result&&palette==28&&tile>=quoteTicker&&tile<=quoteTicker+0x52)x+=wideSide;
            if(map)x+=alpha3_scene::mapShift(palette,wideSide);
            return true;
        };
    }
    auto *dest=frame.pixels.data()+row*wideWidth;
    if(finalePlate){
        v.markObjects=true;v.markLayers=0;
        v.panelObject=[](uint32_t,uint16_t){return true;};
    }
    if(gemWipe){
        // Pen 13 of the original wipe sprites is the blue matte. Track it
        // separately from the colored logo pens that share the same tiles.
        v.markObjects=true;
        v.markLayers=1u<<(16+13);
        v.panelObject=[](uint32_t tile,uint16_t attr){
            return (attr&31)==0x0f&&(tile==0x3b5ce||(tile>=0x3c000&&tile<0x3c300));
        };
    }
    if(data.isAlpha3()&&alpha3Wipe&&detail==4)DrawIsmLine(m,row,dest,true);
    else v.RenderLine(row,dest);
    if(gemWipe){
        constexpr auto pen=cps2recomp::native_video::kPanelPenPixel;
        constexpr int right=wideSide+sourceWidth;
        if(dest[wideSide]&pen)std::fill_n(dest,wideSide,dest[wideSide]);
        if(dest[right-1]&pen)std::fill_n(dest+right,wideSide,dest[right-1]);
        for(int x=0;x<wideWidth;++x)dest[x]&=0xffffff;
    }
    if(finalePlate)ContinueFinalePlate(m,row,dest);
    if(data.zero2alpha&&alpha2Title&&InOpening(main))ContinueTitleMatte(dest);
    if(alpha3Title){
        // The mode title uses a flat plate behind its original logo. Continue
        // its actual row color when both native edges identify the same plate.
        const int stride=m.PictureWidth();
        const auto *original=m.Picture()+row*stride+(stride-sourceWidth)/2;
        if(original[0]==original[sourceWidth-1]){
            std::fill_n(dest,wideSide,original[0]);
            std::fill_n(dest+wideSide+sourceWidth,wideSide,original[0]);
        }
    }
}

static void DrawAlpha2GrassLine(cps2recomp::Video &video,int row,bool slidingPortraits,
                               uint32_t *base,uint32_t *portraits) {
    struct Restore {
        cps2recomp::Video &video;
        decltype(video.wide) wide;
        decltype(video.placeObject) placement;
        unsigned layers,markedLayers;
        bool keepsY,markObjects;
        decltype(video.panelObject) panel;
        ~Restore(){
            video.wide=wide;
            video.placeObject=std::move(placement);
            video.layerMask=layers;
            video.markLayers=markedLayers;
            video.placeObjectKeepsY=keepsY;
            video.markObjects=markObjects;
            video.panelObject=panel;
        }
    } restore{video,video.wide,video.placeObject,video.layerMask,video.markLayers,
              video.placeObjectKeepsY,video.markObjects,video.panelObject};
    video.wide={};
    if(!slidingPortraits){
        video.RenderLine(row,base);
        return;
    }

    // The close-up portraits and their matte use palettes 0x0d..0x16.
    // The smaller Ryu and Ken and the moving grass use other palettes.
    auto portrait=[](uint16_t attr){return (attr&31)>=0x0d&&(attr&31)<=0x16;};
    video.placeObjectKeepsY=true;
    video.placeObject=[&](uint32_t,uint16_t attr,int&,int&){return !portrait(attr);};
    video.RenderLine(row,base);

    video.wide.side=wideSide;
    video.layerMask=1;
    video.markObjects=true;
    video.markLayers=0;
    video.panelObject=nullptr;
    video.placeObject=[&](uint32_t,uint16_t attr,int&,int&){return portrait(attr);};
    video.RenderLine(row,portraits);
}

static bool DrawGemFighterLine(NativeGame &game, SceneFrame &frame, int row) {
    auto &machine = game.machine();
    auto &video = machine.video;
    const bool round = gemfighter::StagePicture(machine);
    if (!round) {
        DrawNativeMenuLine(game, frame, row);
        const unsigned phase = machine.Read16(0xff800c);
        if (machine.Read16(0xff8000) == 0x18 && phase >= 0x4c && phase < 0x50)
            ContinueTitleMatte(frame.pixels.data() + row * wideWidth);
        return false;
    }

    // Compare the PS2 maps in one coordinate system. The second Scroll 1
    // page changes the map origin, so its local register is not the layer's
    // actual travel. The fields below are the slower planes' original ends.
    static constexpr int16_t farPlanes[][3][2] = {
        {{0, 0}, {0, 0}, {0, 0}},
        {{0, 0}, {0, 0}, {0, 0}},
        {{48, 208}, {0, 0}, {88, 168}},
        {{0, 128}, {0, 0}, {0, 0}},
        {{400, 624}, {0, 0}, {0, 0}},
        {{0, 0}, {0, 0}, {0, 0}},
        {{32, 224}, {0, 0}, {64, 192}},
        {{0, 0}, {0, 0}, {32, 224}},
    };
    const unsigned stage = gemfighter::Stage(machine);
    const int left = machine.Read16(gemfighter::cameraLeft);
    const int right = machine.Read16(gemfighter::cameraRight);
    // The live Scroll 2 register already contains the camera for this raster.
    // Gem Fighter subtracts the native left blanking interval when uploading it.
    const int shown = std::clamp(int(int16_t(machine.cpsA[8])) + 64, left, right);
    const int shift = cps2recomp::wide::ViewShift(shown, left, right, wideSide, {});

    const auto previousWide = video.wide;
    auto previousPlacement = std::move(video.placeObject);
    const bool previousKeepsY = video.placeObjectKeepsY;
    video.wide = {};
    video.wide.side = wideSide;
    std::fill(std::begin(video.wide.scroll), std::end(video.wide.scroll), shift);
    if (stage < std::size(farPlanes))
        cps2recomp::wide::FarPlanes(video.wide.scroll, farPlanes[stage], shown, left, right, true, wideSide, {});
    if (stage == 5) {
        // The forge's far plate is painted from column 0 to 511. Showing
        // that entire plate covers the gap above the beams when players jump.
        // The nearer planes and the vertical scroll still follow the game.
        video.wide.scroll[2] = int16_t(machine.cpsA[10]);
    }
    // Only the original paired finish plates use the centred Alpha zoom.
    // Leave Scroll 2, sprites, impact effects and text at game scale.
    if (machine.cpsA[1] == 0x9200 && machine.cpsA[3] == 0x9240) {
        video.wide.plateLayer = -2;
        video.wide.plateSourceWidth = sourceWidth;
        video.wide.plateBottom = 112;
        video.wide.scroll[0] = video.wide.scroll[2] = 0;
    }
    const auto page = machine.cpsA[1];
    const int secondOrigin = gemfighter::ScrollOnePageOrigin(stage);
    auto previousTile = std::move(video.tileOverride);
    if (secondOrigin && (page == gemfighter::firstScrollPage || page == gemfighter::secondScrollPage)) {
        constexpr int pageWidth = 64 * 8;
        const bool onSecondPage = page == gemfighter::secondScrollPage;
        const int alternateDelta = onSecondPage ? secondOrigin : -secondOrigin;
        const auto *alternateMap = machine.videoRam.data() + (onSecondPage ? 0 : 0x10000);
        const int firstX = int16_t(machine.cpsA[6]) - video.wide.scroll[0];
        video.tileOverride = [alternateMap, firstX, alternateDelta]
            (int plane, int, int mapRow, int x, uint16_t &code, uint16_t &attr) {
            if (plane != 0) return false;
            const int localX = firstX + x;
            if (localX >= 0 && localX < pageWidth) return false;
            const int otherX = localX + alternateDelta;
            if (otherX < 0 || otherX >= pageWidth) return false;
            const auto cell = (mapRow & 31) + ((otherX / 8) << 5) + ((mapRow & 32) << 6);
            const auto *tile = alternateMap + 4 * cell;
            code = uint16_t(tile[0] << 8) | tile[1];
            attr = uint16_t(tile[2] << 8) | tile[3];
            return true;
        };
    }
    video.placeObjectKeepsY = true;
    video.placeObject = [shift, regX=machine.objectRegs[4], regY=machine.objectRegs[5]]
                        (uint32_t tile, uint16_t attr, int &x, int &y) {
        const unsigned palette = attr & 31;
        const int top = ((y + 16 - ((attr & 0x80) ? 0 : regY)) & 0x3ff) - 16;
        // The HUD and the falling gems share palettes. Only tiles from the
        // HUD atlas can take the gauge offset when they cross this row.
        const bool hudTile = tile >= 0x34440 && tile < 0x35000;
        const bool gemGauge = hudTile && top >= 184 && palette < 0x10 && palette != 0x0a;
        const bool chestGem = tile >= 0x3c660 && tile < 0x3c780;
        const bool panelFace = palette < 0x1a && (tile == 0x34460 || (tile >= 0x34b00 && tile < 0x34c00));
        if (gemGauge) {
            const int nativeX = NativeObjectX(x, attr, regX);
            x += nativeX < sourceWidth/2 ? -wideSide : wideSide;
        } else if (!panelFace && (chestGem || palette >= 0x10 || palette == 0x0a)) {
            x += shift;
        }
        return true;
    };
    video.RenderLine(row, frame.pixels.data() + row * wideWidth);
    video.tileOverride = std::move(previousTile);
    video.placeObjectKeepsY = previousKeepsY;
    video.placeObject = std::move(previousPlacement);
    video.wide = previousWide;
    return true;
}

void WideScene::line(NativeGame &game,int row) {
    auto &m=game.machine();
    const int camera=m.Read16(0xFF82A2),leftEnd=m.Read16(0xFF82C4),rightEnd=m.Read16(0xFF82C6);
    const bool onStage=rightEnd>=leftEnd+96 && camera>=leftEnd && camera<=rightEnd;
    const unsigned main=m.Read16(0xFF8000),sub=m.Read16(0xFF8004),part=m.Read16(0xFF8008);
    const bool battle=sub==4&&part==(game.data().alpha1||game.data().alpha2Family()?4:6);
    const bool alpha3Demo=(game.data().isAlpha3()||game.data().upper)&&main==0x14&&sub==0&&part==2;
    // HYPER retains its arena maps/camera for match end and the first two
    // result-loader phases. Keep the measured stage/parallax composition until
    // that native camera is cleared; otherwise the backdrop jumps at the KO.
    const bool hyperStageTail=game.data().hyper&&
        ((sub==4&&part==8)||(sub==0xE&&part<=2));
    if(grassShot){
        DrawAlpha2GrassLine(m.video,row,sub==12,grassPlate.data()+row*sourceWidth,
                            frame.pixels.data()+row*wideWidth);
    }else if(authenticIntro){
        const int stride=m.PictureWidth();
        std::copy_n(m.Picture()+row*stride+(stride-sourceWidth)/2,sourceWidth,
                    frame.pixels.data()+row*wideWidth+wideSide);
    } else if(game.data().gemfighter) {
        if(DrawGemFighterLine(game,frame,row)){
            composedCombat=true;
            ++nativeStageLines;
        }else{
            nativeMenuRows[row]=true;
            ++nativeMenuLines;
        }
    } else if(game.data().hasArenaHooks() && onStage && ((main==2&&(battle||hyperStageTail))||alpha3Demo)){
        composedCombat=true;
        DrawSceneLine(game,frame,panel,authenticHealth.data(),row);
        ++nativeStageLines;
    }
    else if(game.data().alpha1) {
        shiftedMenuRows[row]=DrawAlphaMenuLine(game,frame,row);
        nativeMenuRows[row]=true;
        ++nativeMenuLines;
    } else if(game.data().gold || (game.data().alpha2Family()&&main==2&&
               (sub==2||sub==4||sub==6||sub==8))) {
        shiftedMenuRows[row]=DrawAlpha2MenuLine(game,frame,row);
        nativeMenuRows[row]=true;
        ++nativeMenuLines;
    } else if(game.data().hyper) {
        shiftedMenuRows[row]=DrawHyperMenuLine(game,frame,row);
        nativeMenuRows[row]=true;
        ++nativeMenuLines;
    } else {
        DrawNativeMenuLine(game,frame,row);
        nativeMenuRows[row]=true;
        ++nativeMenuLines;
    }
}
rhk::net::Output WideScene::step(NativeGame &game,rhk::net::Pads pads,const std::function<void(int)> &review) {
    if(game.data().mix) {
        auto &machine=game.machine();
        if(machine.pictureLine)throw std::runtime_error("A picture observer is already attached");
        struct Detach {
            cps2recomp::Machine &machine;
            ~Detach(){machine.pictureLine={};}
        } detach{machine};
        machine.pictureLine=review;
        authenticIntro=false;
        return game.step(pads);
    }
    std::fill(frame.pixels.begin(),frame.pixels.end(),0x000F0D0A);
    std::fill(panel.begin(),panel.end(),0);
    if(game.data().hyper)authenticHealth.fill(0);
    auto &m=game.machine();
    composedCombat=false;nativeStageLines=0;nativeMenuLines=0;nativeMenuRows.fill(false);shiftedMenuRows.fill(false);
    if(m.pictureLine)throw std::runtime_error("A picture observer is already attached");
    const bool requestedWide=game.wideGameplay();
    if(UsesAuthenticIntro(game))game.wideGameplay(false);
    struct RestoreFrame {
        NativeGame &game;
        bool requestedWide;
        ~RestoreFrame(){game.machine().pictureLine={};game.wideGameplay(requestedWide);}
    } restore{game,requestedWide};
    m.pictureLine=[&](int row){
        if(row==0){
            authenticIntro=UsesAuthenticIntro(game);
            const unsigned main=m.Read16(0xff8000),step=m.Read16(0xff8004),part=m.Read16(0xff8008);
            grassShot=game.data().alpha2Family()&&Alpha2GrassShot(main,step,part)&&
                !Alpha2FinalePlate(m,main,step);
        }
        line(game,row);
        if(review)review(row);
    };
    authenticIntro=UsesAuthenticIntro(game);
    auto out=game.step(pads);
    for(size_t i=0;i<panel.size();++i)if(panel[i]&0x80000000)frame.pixels[i]=panel[i]&0xFFFFFF;
    if(grassShot){
        // Cover 16:9 by sampling a 384x168 crop from the original 384x224
        // raster. At 4/3 enlargement in each axis the pixels keep their shape.
        constexpr int cropHeight=sourceHeight*sourceWidth/wideWidth;
        constexpr int cropTop=(sourceHeight-cropHeight)/2;
        for(int y=0;y<wideHeight;++y){
            const auto *row=grassPlate.data()+(cropTop+y*cropHeight/wideHeight)*sourceWidth;
            for(int x=0;x<wideWidth;++x){
                auto &pixel=frame.pixels[y*wideWidth+x];
                pixel=(pixel&0x80000000u)?pixel&0xffffffu:row[x*sourceWidth/wideWidth]&0xffffffu;
            }
        }
    }else if(!authenticIntro&&!composedCombat&&!nativeMenuLines)
        ExpandFlatBackdrop(frame.pixels,wideWidth,wideHeight,wideSide,0,384,224);
    return out;
}

std::vector<uint32_t> ReadMixFrame(const NativeGame &game) {
    const auto &machine=game.machine();
    constexpr int pixels=cps2recomp::Video::kTurboWidth*cps2recomp::Video::kTurboHeight;
    std::vector<uint32_t> picture(machine.Picture(),machine.Picture()+pixels);
    for(auto &pixel:picture)pixel|=0xff000000u;
    return picture;
}

std::vector<uint32_t> ReadAuthenticFrame(const NativeGame &game, const WideScene *scene) {
    const auto &machine = game.machine();
    const int stride = machine.PictureWidth();
    if (stride < sourceWidth) throw std::runtime_error("Invalid native game canvas");
    const auto *source = machine.Picture() + (stride - sourceWidth) / 2;
    std::vector<uint32_t> picture(sourceWidth * sourceHeight);
    for (int y = 0; y < sourceHeight; ++y)
        std::copy_n(source + y * stride, sourceWidth, picture.data() + y * sourceWidth);

    if (scene && protectSuperMeters(game.data())) {
        const auto &hud = scene->hudPixels();
        const auto &data=game.data();
        const unsigned address=data.alpha1?0xae00:0x8100;
        const int stage=(unsigned(machine.ram[address])*256+machine.ram[address+1])/2;
        const bool alpha3=Alpha3Presentation(data);
        const bool wide=game.wideGameplay();
        const int wing=alpha3&&!wide?0:arena::ends(stage,data.alpha2Family(),data.alpha1).wing;
        for (int y = meterFirstRow; y < sourceHeight; ++y) {
            for (int x = 0; x < sourceWidth; ++x) {
                const auto pixel = hud[y * wideWidth + wideMeterColumn(x,wing)];
                if (alpha3&&wide&&((pixel>>24)&31)==alpha3AnnouncementPalette)continue;
                if (pixel & 0x40000000u) picture[y * sourceWidth + x] = pixel;
            }
        }
    }
    if(scene&&game.data().hyperMax){
        const auto &hud=scene->authenticHealthPixels();
        for(size_t i=0;i<hud.size();++i)
            if(hud[i]&0x40000000u)picture[i]=hud[i];
    }
    for (auto &pixel : picture) pixel |= 0xFF000000u;
    return picture;
}
}
