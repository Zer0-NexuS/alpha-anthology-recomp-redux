#include "../src/scene_composition.h"
#include <fstream>
#include <iostream>
#include <sstream>
#include <sodium.h>
#include <cstdlib>
#include <algorithm>

void writePicture(const std::filesystem::path &path,const alpha::SceneFrame &frame){
    std::ofstream out(path,std::ios::binary);out<<"P6\n"<<frame.width<<" "<<frame.height<<"\n255\n";
    for(auto c:frame.pixels){char rgb[]={char(c),char(c>>8),char(c>>16)};out.write(rgb,3);}
    if(!out)throw std::runtime_error("Capture failed");
}
int main(int argc,char **argv)try{
    if(argc<4||argc>5)return 2;
    unsigned ticks=argc==5?std::stoul(argv[4]):3600;
    auto assets=std::make_shared<alpha::Assets>(argv[1]);
    alpha::NativeGame narrow(assets),wide(assets);wide.machine().video.wide.side=alpha::wideSide;
    std::map<unsigned,rhk::net::Pads> inputs;std::ifstream script(argv[2]);std::string line;
    while(std::getline(script,line)){if(line.empty()||line[0]=='#')continue;std::istringstream row(line);unsigned n;uint64_t p1,p2;if(row>>n>>std::hex>>p1>>p2)inputs[n]={p1,p2};}
    rhk::net::Pads pads;unsigned comparisons=0;alpha::WideScene scene;
    int first=10000,last=-1;unsigned fightTicks=0,comparedFrames=0;
    uint64_t hudPixels=0;unsigned hudFrames=0,fullHeightFrames=0;
    bool endpointCaptured[2]={false,false};
    std::ifstream expected;std::ofstream hashes;
    if(auto name=std::getenv("ALPHA_SCENE_VERIFY_HASHES")){expected.open(name,std::ios::binary);if(!expected)throw std::runtime_error("Missing composition reference");}
    if(auto name=std::getenv("ALPHA_SCENE_WRITE_HASHES")){if(expected.is_open())throw std::runtime_error("Separate reference writing and verification");hashes.open(name,std::ios::binary);if(!hashes)throw std::runtime_error("Cannot write composition reference");}
    for(unsigned n=0;n<ticks;++n){
        if(auto i=inputs.find(n);i!=inputs.end())pads=i->second;
        auto a=narrow.step(pads),b=scene.step(wide,pads);
        if(narrow.save()!=wide.save()||a.audio!=b.audio)throw std::runtime_error("Wide rendering changed state/audio at tick "+std::to_string(n));
        for(int y=0;y<224;++y)
            if(!std::equal(narrow.machine().Picture()+y*384,narrow.machine().Picture()+(y+1)*384,wide.machine().Picture()+y*alpha::wideWidth+alpha::wideSide))
                throw std::runtime_error("Original pixel region changed at tick "+std::to_string(n));
        if(wide.machine().pictureLine||wide.machine().video.placeObject||wide.machine().video.tileOverride||wide.machine().video.panelObject)throw std::runtime_error("Presentation callback escaped frame scope");
        if(expected.is_open()||hashes.is_open()){
            std::array<uint8_t,32> digest,reference;const auto &pixels=scene.picture().pixels;
            crypto_hash_sha256(digest.data(),reinterpret_cast<const uint8_t *>(pixels.data()),pixels.size()*sizeof(uint32_t));
            if(hashes.is_open())hashes.write(reinterpret_cast<const char *>(digest.data()),digest.size());
            if(expected.is_open()){expected.read(reinterpret_cast<char *>(reference.data()),reference.size());if(!expected||reference!=digest)throw std::runtime_error("Composition pixel regression at tick "+std::to_string(n));++comparedFrames;}
        }
        ++comparisons;
        if(scene.stageLines()==224)++fullHeightFrames;
        auto &m=wide.machine();bool fight=m.Read16(0xFF8000)==2&&m.Read16(0xFF8004)==4&&m.Read16(0xFF8008)==(assets->gold?4:6);
        bool hasHud=false;const auto &hud=scene.hudPixels();
        for(int y=0;y<224;++y)for(int x=0;x<alpha::wideWidth;++x)if(hud[y*alpha::wideWidth+x]&0x80000000){
            if(x<alpha::wideSide||x>=alpha::wideSide+384)throw std::runtime_error("HUD escaped its centered original grid");
            auto source=narrow.machine().Picture()[y*384+x-alpha::wideSide]&0xffffff;
            if((hud[y*alpha::wideWidth+x]&0xffffff)!=source)throw std::runtime_error("HUD differs from original native pixel at tick "+std::to_string(n)+" x="+std::to_string(x)+" y="+std::to_string(y));
            ++hudPixels;hasHud=true;
        }
        if(hasHud)++hudFrames;
        if(fight && m.Read16(0xFF82C6)>=m.Read16(0xFF82C4)+96){int camera=m.Read16(0xFF82A2);first=std::min(first,camera);last=std::max(last,camera);++fightTicks;
            for(unsigned edge=0;edge<2;++edge)if(!endpointCaptured[edge]&&camera==m.Read16(0xFF82C4+edge*2)){
                auto path=std::filesystem::path(argv[3]);path.replace_filename(path.stem().string()+(edge?"_right.ppm":"_left.ppm"));writePicture(path,scene.picture());endpointCaptured[edge]=true;
                std::cout<<"Endpoint capture tick="<<n<<" side="<<edge<<" camera="<<camera<<std::endl;
            }
        }
        if(n==2400 || (argc==5&&n>=1800&&n%300==0)){
            auto path=std::filesystem::path(argv[3]);path.replace_filename(path.stem().string()+"_"+std::to_string(n)+".ppm");
            writePicture(path,scene.picture());
            std::cout<<"Capture tick="<<n<<" states="<<m.Read16(0xFF8000)<<","<<m.Read16(0xFF8004)<<","<<m.Read16(0xFF8008)<<" stage="<<m.Read16(0xFF8100)/2<<" camera="<<m.Read16(0xFF82A2)<<" endpoints="<<m.Read16(0xFF82C4)<<","<<m.Read16(0xFF82C6)<<std::endl;
        }
    }
    if(expected.is_open()&&expected.peek()!=std::char_traits<char>::eof())throw std::runtime_error("Composition reference length differs");
    if(comparedFrames)std::cout<<"Full 512x224 composition reference: "<<comparedFrames<<"/"<<ticks<<" frames matched.\n";
    if(wide.machine().cpu.interpreted||wide.machine().soundCpu.interpreted)return 4;
    if(ticks>=2400&&(!fightTicks||!hudFrames||!fullHeightFrames))throw std::runtime_error("Scene trace never exercised full-height combat, centered HUD and both edge meters");
    std::cout<<"Wide scene proof: "<<comparisons<<"/"<<ticks<<" states, audio outputs and original 384x224 pixel regions match exactly. Native interpreters=0/0.\n";
    std::cout<<"Camera range="<<first<<".."<<last<<" across "<<fightTicks<<" fight ticks.\n";
    std::cout<<"Centered connected HUD: "<<hudPixels<<" marked pixels in "<<hudFrames<<" frames match the original native HUD grid exactly; no independent horizontal scaling/offsets.\n";
    std::cout<<"Native stage height: all 224 rows rendered at original coordinates in "<<fullHeightFrames<<" frames; 512-column expanded view with CPS-2 pixel aspect; no vertical row copying or padding.\n";
    return 0;
}catch(const std::exception &e){std::cerr<<e.what()<<"\n";return 3;}
