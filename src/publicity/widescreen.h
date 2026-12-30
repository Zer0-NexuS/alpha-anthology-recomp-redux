// SPDX-License-Identifier: GPL-3.0-only
// PUBLICITY/CPS Changer adapter. Stage-end and parallax rules follow Tommy
// McLeroy's cps2recomp games/sfa/src/widescreen.cpp and fight/wide_ends.h.
#pragma once
#include "../../third_party/publicity-cps2recomp/machine/machine.h"
#include "../../third_party/cps2recomp/fight/wide_ends.h"
#include "../widescreen_projection.h"
#include "viewport_operands.h"

namespace alpha::publicity {
// Native camera/player viewport operands use Gold's rule. Stage art and the
// original map update/parallax routines remain CP Changer's own. Its object
// callback subtracts the returned presentation offset.
class Widescreen {
    inline static thread_local Widescreen* active_=nullptr;
    cps2recomp::Machine* machine_=nullptr;
    int shift_=0;bool choosing_=false,versus_=false,transition_=false;
    int previousCamera_=0;unsigned previousStage_=~0u;bool previousValid_=false;
    viewport::State nativeViewport_;
    int wings_[256]={};
    static int object(uint32_t tile,uint16_t attr,int entry){
        const auto& self=*active_;const unsigned palette=attr&31;
        if(self.choosing_||self.versus_){
            // Complete original left portrait, fighter and name grids.
            // Original 8x7 portrait grids include six supplemental shoulder/
            // helmet cells (Chun-Li, Sodom, Bison) and Dan's separate grid.
            const bool portrait=(tile>=0xd400&&tile<0xe400)||
                (tile>=0xec13&&tile<=0xec18)||(tile>=0xf139&&tile<=0xf166);
            if(self.versus_){
                const bool caption=palette==0x12&&tile>=0xc1d0&&tile<0xc1f0;
                return portrait||caption?self.wings_[entry&255]:0;
            }
            const bool fighter=palette<16&&tile<0xb000;
            const bool name=palette==0x12&&tile>=0xc100&&tile<0xc1e0;
            const bool shadow=palette==31&&tile>=0xb7a0&&tile<0xb7b0;
            const bool modeBox=((palette==12||palette==13)&&((tile==0xc23f||tile==0xc252||tile==0xc25a||tile==0xc25e)||(tile>=0xc25f&&tile<=0xc29f)||(tile>=0xc2d9&&tile<=0xc2fe)))||((palette==8||palette==10)&&tile==0xc261);
            return portrait||fighter||name||shadow||modeBox?self.wings_[entry&255]:0;
        }
        const bool shadow=palette==31&&tile>=0xb7a0&&tile<0xb7b0;
        const bool panel=palette>=0x1a&&!shadow;
        return panel?0:-self.shift_;
    }
    static bool tile(int which,int mapColumn,int row,int at,uint16_t& code,uint16_t& attr){
        const auto& self=*active_;
        if(!self.transition_||which!=0)return false;
        // The original Z/round wipe fills 48 columns of scroll 1. Continue
        // its edge cells in the added margins; keep the center and its timing.
        const unsigned first=((64u+self.machine_->cpsA[6])&511u)>>3;
        const unsigned last=((447u+self.machine_->cpsA[6])&511u)>>3;
        const unsigned column=at<64?(first+((unsigned(mapColumn)-first)&1))&63:
            (last-((last-unsigned(mapColumn))&1))&63;
        const unsigned index=(row&31)+(column<<5)+((row&32)<<6);
        const unsigned base=(unsigned(self.machine_->cpsA[1])*256)&~0x3fffu&0x3ffff;
        if(base+index*4+4>self.machine_->videoRam.size())return false;
        const auto*p=self.machine_->videoRam.data()+base+index*4;
        code=(p[0]<<8)|p[1];attr=(p[2]<<8)|p[3];
        return true;
    }
public:
    void beforeFrame(cps2recomp::Machine& m,bool enabled){
        m.video.wide={};shift_=0;choosing_=versus_=transition_=false;
        nativeViewport_.side=0;m.cpu.ownContext=&nativeViewport_;
        const auto main=m.Read16(0xff8000),step=m.Read16(0xff8004),part=m.Read16(0xff8008);
        const bool attract=main==0x10||main==0x28;
        // The first nine scenes include the original demo clips.
        // Bison and Rose lead directly into the selected-aspect title.
        const bool intro=attract&&step<10;
        const bool bisonRose=attract&&step==10;
        if(!enabled||intro){previousValid_=false;return;}
        active_=this;machine_=&m;
        auto& wide=m.video.wide;wide.side=64;wide.signedCps1X=true;
        choosing_=main==2&&step==2;
        versus_=main==2&&step==4&&part==2;
        if(choosing_||versus_){const auto*p=m.ObjectsToCome();for(unsigned n=0;n<256;n++){const int x=int16_t((p[n*8]<<8)|p[n*8+1]);wings_[n]=x<256?64:-64;}}
        transition_=versus_||(main==2&&((step==4&&part==6)||step==6||step==8));
        // Fade tasks retain the outgoing plate until it reaches black.
        // Preserve its presentation policy for the lifetime of that plate.
        const bool notice=((main==8||main==0x20)&&step==2)||main==0x0a||main==0x22;
        const bool title=(attract&&step==12)||main==0x12||main==0x2a;
        const bool ranking=((main==0x14||main==0x2c)&&step==0)||main==0x16||main==0x2e;
        wide.solidIntroEdges=notice||title;
        wide.expandIntroEdges=wide.solidIntroEdges||bisonRose;
        if(bisonRose)wide.scroll[2]=-64;
        if(ranking)wide.scroll[1]=wide.scroll[2]=-64;
        const int camera=int16_t(m.Read16(0xff82a0)),lo=m.Read16(0xff82c4),hi=m.Read16(0xff82c6);
        const unsigned stage=m.Read16(0xffae00)/2;
        constexpr auto &ends=viewport::stageEnds;
        const bool fight=main==2&&step==4;
        nativeViewport_.side=fight?64:0;
        wide.outboardMeters=fight&&part==4;
        const bool valid=fight&&stage<std::size(ends)&&hi>=lo+128&&camera>=lo&&camera<=hi;
        // The original scanout's scroll registers and object list show the
        // previous camera. Keep the adapter on that same field, as upstream
        // SFA's g_cameraBefore does, instead of moving it a field early.
        const int shown=previousValid_&&previousStage_==stage&&previousCamera_>=lo&&previousCamera_<=hi?previousCamera_:camera;
        previousCamera_=camera;previousStage_=stage;previousValid_=valid;
        if(valid){
            // Gold's native camera now stops64+stage-end pixels inward.
            // The stage uses the widened 512-column viewport and the
            // accepted per-stage end margins, at the native map's pixel scale.
            shift_=cps2recomp::wide::ViewShift(shown,lo,hi,64,ends[stage]);
            wide.scroll[1]=shift_;
            // Project this SAME effective view through the plane's native1/2
            // rate. Independent fitting separates the city from the opening
            // in Ryu's foreground: the rejected132 regression. Keep133's
            // proven phase coupling with the new Gold native camera limits.
            wide.scroll[2]=alpha_wide_projected_shift(shift_,shown-lo,64,1,2);
            if(const int end=viewport::exposedFarArtLast[stage])
                wide.scroll[2]=alpha_wide_fit_projected_shift(shift_,shown-lo,64,1,2,
                    64+ends[stage].left,hi-lo-64-ends[stage].right,0,end,512);
        }
        wide.object=object;wide.tile=transition_?tile:nullptr;
    }
};
}
