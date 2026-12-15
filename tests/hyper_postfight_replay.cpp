// Replay an ordinary-input freeze and compare the still-live stage against
// its camera/parallax model at raster time, including the results transition.
#include "../src/scene_composition.h"
#include "../src/state_with_frame.h"
#include "../third_party/cps2recomp/fight/wide_ends.h"
#include <fstream>
#include <iostream>

int main(int argc,char **argv)try{
    if(argc<3||argc>4)return 2;
    auto assets=std::make_shared<alpha::Assets>(argv[1]);
    std::ifstream in(argv[2],std::ios::binary);
    const std::vector<uint8_t> file((std::istreambuf_iterator<char>(in)),{});
    const auto frozen=alpha::DecodeStateWithFrame(file);
    alpha::NativeGame original(assets),wide(assets);
    original.load(frozen.state);wide.load(frozen.state);alpha::WideScene scene;
    if(!assets->hyper||!wide.wideGameplay())throw std::runtime_error("Expected actual full-width HYPER freeze");
    uint64_t pixels=0;unsigned liveRows=0,tailFrames=0,menuFrames=0;
    for(unsigned tick=0;tick<60;++tick){
        std::array<bool,224> tail{};
        std::vector<uint32_t> expected(512*224);
        auto &m=original.machine();
        m.pictureLine=[&](int y){
            const int camera=m.Read16(0xff82a2),lo=m.Read16(0xff82c4),hi=m.Read16(0xff82c6);
            const unsigned main=m.Read16(0xff8000),sub=m.Read16(0xff8004),part=m.Read16(0xff8008);
            tail[y]=main==2&&hi>=lo+96&&camera>=lo&&camera<=hi&&
                ((sub==4&&part==8)||(sub==14&&part<=2));
            if(!tail[y])return;
            if(m.Read16(0xff8100)!=0)throw std::runtime_error("This measured background fixture is stage zero only");
            auto &v=m.video;const auto options=v.wide;const auto layers=v.layerMask;auto tile=v.tileOverride;
            constexpr cps2recomp::wide::Ends ends{14,14};
            v.wide={};v.wide.side=64;v.wide.fillHoles=true;
            for(auto &scroll:v.wide.scroll)scroll=cps2recomp::wide::ViewShift(camera,lo,hi,64,ends);
            const int from=lo+64+ends.left,to=hi-64-ends.right;
            v.wide.scroll[0]=cps2recomp::wide::FarScroll(79,hi-lo,camera,lo,hi,from,to,64,ends);
            v.wide.scroll[2]=cps2recomp::wide::FarScroll(236,hi-lo,camera,lo,hi,from,to,64,ends);
            std::array<uint16_t,3> zero;
            for(unsigned n=0;n<3;++n)zero[n]=original.resourceMap().PlaneCodeForRender(n,0);
            v.tileOverride=[&](int plane,int,int,int,uint16_t &code,uint16_t &attr){
                if(!attr&&code==zero[plane]){code=assets->transparentTiles[plane];return true;}return false;
            };
            v.layerMask&=~1u; // Only the measured object-free wall/sky region is compared.
            v.RenderLine(y,expected.data()+y*512);
            v.wide=options;v.layerMask=layers;v.tileOverride=std::move(tile);
        };
        const auto a=original.step({1,0});m.pictureLine={};
        const auto b=scene.step(wide,{1,0});
        if(tick==0&&argc==4){
            std::ofstream out(argv[3],std::ios::binary);out<<"P6\n512 224\n255\n";
            for(auto c:scene.picture().pixels){const char rgb[]={char(c),char(c>>8),char(c>>16)};out.write(rgb,3);}
            if(!out)throw std::runtime_error("Cannot save actual fixed-camera capture");
        }
        if(original.save()!=wide.save()||a.audio!=b.audio)throw std::runtime_error("Post-fight rendering changed state/audio");
        bool hasTail=false;
        for(unsigned y=0;y<224;++y)if(tail[y]){
            hasTail=true;++liveRows;
            if(scene.menuRow(y))throw std::runtime_error("Live post-fight stage reverted to menu composition at tick "+std::to_string(tick));
            if(y>=40&&y<120)for(unsigned x=200;x<312;++x){
                if((expected[y*512+x]&0xffffff)!=(scene.picture().pixels[y*512+x]&0xffffff))
                    throw std::runtime_error("Post-fight background moved off its measured camera/parallax grid");
                ++pixels;
            }
        }
        if(hasTail)++tailFrames;else ++menuFrames;
    }
    if(!tailFrames||!menuFrames||!pixels)throw std::runtime_error("Replay missed the stage-to-menu transition");
    if(wide.machine().cpu.interpreted||wide.machine().soundCpu.interpreted)throw std::runtime_error("Interpreter used");
    std::cout<<"HYPER post-fight camera: frames=60 tail_frames="<<tailFrames<<" menu_frames="<<menuFrames
        <<" live_stage_rows="<<liveRows<<" background_pixels="<<pixels
        <<" state_audio_equal=1 interpreted=0/0\n";
    return 0;
}catch(const std::exception &e){std::cerr<<e.what()<<'\n';return 1;}
