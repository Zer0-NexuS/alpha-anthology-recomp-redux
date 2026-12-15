#include "../src/presentation_options.h"
#include <array>
#include <iostream>
#include <set>

int main()try{
    using namespace alpha;unsigned cases=0;
    auto need=[](bool value,const char *why){if(!value)throw std::runtime_error(why);};
    std::vector<uint32_t> source{1,2,3,2,0,4,5,6,7},out;
    need(FilterPixels(source,3,3,VideoFilter::Normal2x,out)==2&&out.size()==36,"Normal2x output dimensions differ");
    for(unsigned y=0;y<3;++y)for(unsigned x=0;x<3;++x)for(unsigned yy=0;yy<2;++yy)for(unsigned xx=0;xx<2;++xx)need(out[(y*2+yy)*6+x*2+xx]==source[y*3+x],"Normal2x changes a source pixel");++cases;
    std::set<uint32_t> colors(source.begin(),source.end());for(auto c:out)need(colors.contains(c),"Normal2x invented a palette color");++cases;
    FilterPixels(source,3,3,VideoFilter::Sharp,out);
    for(unsigned y=0;y<3;++y)for(unsigned x=0;x<3;++x)for(unsigned yy=0;yy<2;++yy)for(unsigned xx=0;xx<2;++xx)need(out[(y*2+yy)*6+x*2+xx]==source[y*3+x],"Sharp prescale changes original pixels");++cases;
    for(auto f:{VideoFilter::Nearest,VideoFilter::Bilinear,VideoFilter::CRT}){auto before=out;need(FilterPixels(source,3,3,f,out)==1&&out==before,"Direct filter changes source geometry");++cases;}
    std::array<uint32_t,1> one{0xff345678};for(auto f:{VideoFilter::Normal2x,VideoFilter::Sharp}){FilterPixels(one,1,1,f,out);need(out==std::vector<uint32_t>(4,one[0]),"Filter edge clamp differs");++cases;}
    for(unsigned strength:{0,35,100}){auto mask=CRTMask(224,strength);need(mask.size()==896,"CRT mask dimensions differ");for(unsigned i=0;i<mask.size();++i)need(mask[i]==(i%4>=2?(strength*255/100)<<24:0),"CRT alpha pattern differs");++cases;}
    for(unsigned filter=0;filter<5;++filter){PresentationOptions p;p.filter=VideoFilter(filter);p.windowWidth=2560;p.windowHeight=1440;p.scanlines=65;p.vsync=false;need(PresentationOptions::decode(p.encode())==p,"Video settings did not persist");++cases;}
    for(auto text:{"ALPHA1 0 0","ALPHA2 0 0 0 100 0","ALPHA3 0 0 0 100 0 1 1","ALPHA4 0 0 0 100 0 1 1 0"}){auto p=PresentationOptions::decode(text);need(p.filter==VideoFilter::Normal2x&&p.vsync&&p.windowWidth==1920&&p.windowHeight==1080,"Legacy video defaults differ");++cases;}
    need(PresentationOptions{}.filter==VideoFilter::Normal2x,"New installation default differs");++cases;
    need(PresentationOptions::decode("ALPHA5 0 0 0 100 0 1 1 0 0 35 1 1920 1080").filter==VideoFilter::Normal2x,"Old default did not migrate");++cases;
    PresentationOptions nearest;nearest.filter=VideoFilter::Nearest;need(PresentationOptions::decode(nearest.encode()).filter==VideoFilter::Nearest,"Explicit new Nearest choice lost");++cases;
    for(auto text:{"ALPHA5 0 0 0 100 0 1 1 0 5 35 1 1920 1080","ALPHA5 0 0 0 100 0 1 1 0 0 101 1 1920 1080","ALPHA5 0 0 0 100 0 1 1 0 0 35 2 1920 1080","ALPHA5 0 0 0 100 0 1 1 0 0 35 1 639 1080","ALPHA5 0 0 0 100 0 1 1 0 0 35 1 1920 9000","ALPHA5 0 0 0 100 0 1 1 0 0 35 1 1920"}){bool rejected=false;try{PresentationOptions::decode(text);}catch(const std::exception&){rejected=true;}need(rejected,"Invalid video preference accepted");++cases;}
    std::cout<<"Video filters/preferences: "<<cases<<"/29 pixel, edge, palette, CRT strength, persistence, migration and invalid-setting cases passed.\n";
    return cases==29?0:2;
}catch(const std::exception &e){std::cerr<<e.what()<<"\n";return 1;}
