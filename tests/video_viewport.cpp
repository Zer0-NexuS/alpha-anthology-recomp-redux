#include "../src/video_viewport.h"
#include "../src/video_geometry.h"
#include "../src/presentation_options.h"
#include <iostream>
#include <stdexcept>
#include <vector>

void need(bool value,const char *why){if(!value)throw std::runtime_error(why);}
bool same(double a,double b){return std::abs(a-b)<0.00001;}
int main()try{
    using alpha::DisplayMode;unsigned cases=0;
    struct Example{int w,h;double wideW,wideH,authW,authH,integerW,integerH;};
    for(auto e:{Example{1920,1080,1920,1080,1440,1080,1536,896},Example{2048,1152,2048,1152,1536,1152,1920,1120},
                Example{2560,1440,2560,1440,1920,1440,2304,1344},Example{3840,2160,3840,2160,2880,2160,3456,2016},
                Example{1280,1024,1280,720,1280,960,1152,672}}){
        for(auto mode:{DisplayMode::Wide,DisplayMode::Authentic,DisplayMode::IntegerPixels}){
            auto v=alpha::VideoViewport(e.w,e.h,mode==DisplayMode::Wide?alpha::wideWidth:384,224,mode);
            double expectedW=mode==DisplayMode::Wide?e.wideW:mode==DisplayMode::Authentic?e.authW:e.integerW;
            double expectedH=mode==DisplayMode::Wide?e.wideH:mode==DisplayMode::Authentic?e.authH:e.integerH;
            need(same(v.width,expectedW)&&same(v.height,expectedH)&&same(v.x,(e.w-expectedW)/2)&&same(v.y,(e.h-expectedH)/2),"Incorrect display geometry");++cases;
        }
        const auto wide=alpha::VideoViewport(e.w,e.h,alpha::wideWidth,224,DisplayMode::Wide);
        const auto original=alpha::VideoViewport(e.w,e.h,384,224,DisplayMode::Authentic);
        need(same((wide.width/alpha::wideWidth)/(wide.height/224),7.0/9)&&
             same((original.width/384)/(original.height/224),7.0/9),"CPS-2 pixel aspect changed between original and widescreen");++cases;
    }
    auto near=alpha::VideoViewport(2048,1151,480,270,DisplayMode::Wide);
    need(same(near.height,1151)&&same(near.width/near.height,16.0/9)&&near.x<1,"Near-16:9 output has excessive borders");++cases;
    auto empty=alpha::VideoViewport(0,1080,480,270,DisplayMode::Wide);need(empty.width==0&&empty.height==0,"Minimized viewport is invalid");++cases;
    std::vector<uint32_t> frame(480*270,0xBADBAD);constexpr uint32_t beige=0xBBDDDF;
    for(int y=23;y<247;++y)std::fill_n(frame.begin()+y*480+48,384,beige);
    frame[100*480+200]=0x123456;auto before=frame;
    need(alpha::ExpandFlatBackdrop(frame,480,270,48,23,384,224),"Flat native backdrop not expanded");
    for(int y=0;y<270;++y)for(int x=0;x<480;++x){bool original=x>=48&&x<432&&y>=23&&y<247;need(frame[y*480+x]==(original?before[y*480+x]:beige),"Backdrop expansion changed artwork");}++cases;
    frame=before;frame[23*480+50]=0x111111;before=frame;
    need(!alpha::ExpandFlatBackdrop(frame,480,270,48,23,384,224)&&frame==before,"Nonuniform edge artwork was duplicated");++cases;
    for(unsigned mode=0;mode<3;++mode){alpha::PresentationOptions p;p.original=mode!=0;p.integerPixels=mode==2;p.vibration={false,true};p.volume=35;need(alpha::PresentationOptions::decode(p.encode())==p,"Display preferences do not persist");++cases;}
    for(auto text:{"ALPHA1 1 0","ALPHA2 1 0 0 100 0","ALPHA3 1 0 0 100 0 1 1"}){auto p=alpha::PresentationOptions::decode(text);need(p.original&&!p.integerPixels,"Legacy original mode did not migrate to authentic 4:3");++cases;}
    for(auto text:{"ALPHA4 0 0 0 100 0 1 1 1","ALPHA4 1 0 0 100 0 1 1 2","ALPHA4 1 0 0 100 0 1 1"}){bool rejected=false;try{alpha::PresentationOptions::decode(text);}catch(const std::exception&){rejected=true;}need(rejected,"Invalid display preference accepted");++cases;}
    std::cout<<"Viewport/backdrop/preferences: "<<cases<<"/33 scenarios passed; 5 output sizes x 3 modes, matching native 7:9 pixel aspect in 4:3/wide, near-16:9/minimized cases, exact artwork preservation, three-mode persistence and legacy/invalid preferences.\n";
    return cases==33?0:2;
}catch(const std::exception &e){std::cerr<<e.what()<<"\n";return 1;}
