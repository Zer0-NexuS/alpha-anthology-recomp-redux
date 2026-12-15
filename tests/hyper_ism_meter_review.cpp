// Original UI selects each ISM. Only gauge charge is assisted in this private test.
#include "../src/scene_composition.h"
#include "hyper_graphics_ack.h"
#include <sodium.h>
#include <fstream>
#include <iostream>
#include <map>
#include <set>
#include <sstream>
thread_local bool currentHud=false;
static bool marked(uint32_t,uint16_t){return currentHud;}
static void picture(const std::filesystem::path&p,const uint32_t*data,int width){
    std::ofstream f(p,std::ios::binary);f<<"P6\n"<<width<<" 224\n255\n";
    for(int i=0;i<width*224;++i){auto c=data[i];char b[]={char(c),char(c>>8),char(c>>16)};f.write(b,3);}
    if(!f)throw std::runtime_error("Capture failed");
}
int main(int argc,char**argv)try{
    if(argc!=4||sodium_init()<0)return 2;
    auto assets=std::make_shared<alpha::Assets>(argv[1]);
    if(std::string(assets->key())!="hyper")throw std::runtime_error("Requires original HYPER");
    std::map<unsigned,rhk::net::Pads> script;std::ifstream file(argv[2]);std::string text;unsigned confirm=0;
    while(std::getline(file,text)){std::istringstream row(text);unsigned f;uint64_t a,b;if(row>>f>>std::hex>>a>>b){script[f]={a,b};if(!confirm&&f>=320&&(a&16)&&(b&16))confirm=f;}}
    if(!confirm)throw std::runtime_error("No original character confirmation");
    const auto out=std::filesystem::path(argv[3]);std::filesystem::create_directories(out);
    std::set<unsigned> modes;unsigned cases=0;uint64_t lower=0,upper=0;
    for(unsigned direction:{0u,4u,8u}){
        alpha::NativeGame game(assets);game.wideGameplay(true);hyperGraphicsAudioAck(game);alpha::WideScene scene;rhk::net::Pads pads{};
        for(unsigned f=0;f<3600;++f){
            if(auto it=script.find(f);it!=script.end())pads=it->second;
            if(f>=confirm+3)pads={};
            if(f>=confirm+60&&f<confirm+62)pads={8,8};
            if(f>=confirm+120&&f<confirm+123)pads={16,16};
            if(f>=confirm+240&&f<confirm+243)pads={16,16};
            if(f>=confirm+300&&f<confirm+340)pads={direction,direction};
            if(f>=confirm+400&&f<confirm+403)pads={16,16};
            if(f>=confirm+520&&f<confirm+523)pads={16,16};
            if(f>=confirm+640&&f<confirm+643)pads={16,16};
            scene.step(game,pads);
            if(direction==4&&f>=confirm&&f<=confirm+460&&(f-confirm)%40==0)picture(out/("ui-field"+std::to_string(f)+".ppm"),scene.picture().pixels.data(),512);
        }
        auto&m=game.machine();const unsigned ism=m.Read8(0xff8533),other=m.Read8(0xff8933);
        std::cout<<"ORIGINAL_ISM_UI direction="<<direction<<" ism="<<ism<<","<<other<<" chars="<<unsigned(m.Read8(0xff8503))<<","<<unsigned(m.Read8(0xff8903))<<" mode="<<m.Read16(0xff8000)<<","<<m.Read16(0xff8004)<<","<<m.Read16(0xff8008)<<std::endl;
        if(m.Read16(0xff8000)!=2||m.Read16(0xff8004)!=4||m.Read16(0xff8008)!=6||m.Read8(0xff8503)||m.Read8(0xff8903)||ism!=other||(ism!=0&&ism!=1&&ism!=255))throw std::runtime_error("ISM UI route did not reach the expected Ryu match");
        if(!modes.insert(ism).second)continue;
        const auto state=game.save();
        for(unsigned gauge:{0u,24u,48u,96u,144u}){
            game.load(state);hyperGraphicsAudioAck(game);auto&m=game.machine();
            for(unsigned f=0;f<5;++f){m.Write16(0xff851e,gauge);m.Write16(0xff891e,gauge);scene.step(game,{});}
            const auto stem="ism"+std::to_string(ism)+"-gauge"+std::to_string(gauge);
            picture(out/(stem+"-wide.ppm"),scene.picture().pixels.data(),512);
            auto&v=m.video;auto wide=v.wide;auto place=v.placeObject;auto panel=v.panelObject;
            const auto layers=v.layerMask,layerMarks=v.markLayers;const bool marks=v.markObjects,keepsY=v.placeObjectKeepsY;
            const int regX=m.objectRegs[4],regY=m.objectRegs[5];
            auto hud=[=](uint16_t attr,int x,int y){
                const unsigned set=attr&31;
                const int px=((x+((attr&128)?regX:0)+64-regX)&1023)-64;
                const int py=((y+((attr&128)?regY:0)+16-regY)&1023)-16;
                return (set>=0x15&&set<=0x18)||(set>=0x1a&&set<=0x1f)||(((x>>13)&7)==7&&py>=-16&&py<32&&(px<32||px>=352));
            };
            v.wide={};v.markObjects=true;v.markLayers=0;v.placeObjectKeepsY=true;v.panelObject=marked;
            std::array<uint32_t,384*224> native;
            for(int y=0;y<224;++y){
                v.layerMask=y>=200?1u:layers;
                v.placeObject=[=](uint32_t,uint16_t attr,int&x,int&py){currentHud=hud(attr,x,py);return y<200||currentHud;};
                v.RenderLine(y,native.data()+384*y);
            }
            v.wide=wide;v.placeObject=place;v.panelObject=panel;v.layerMask=layers;v.markLayers=layerMarks;v.markObjects=marks;v.placeObjectKeepsY=keepsY;
            picture(out/(stem+"-original-hud.ppm"),native.data(),384);
            unsigned checked[3]={};
            for(int y=0;y<224;++y)for(int x=0;x<384;++x)if(native[y*384+x]&0x40000000){
                const int shift=y<200?64:x<192?0:128;
                if((native[y*384+x]&0xffffff)!=(scene.picture().pixels[y*512+x+shift]&0xffffff))throw std::runtime_error("Original HUD pixel differs: "+stem+" at"+std::to_string(x)+","+std::to_string(y));
                ++checked[y<200?2:x>=192];
            }
            if(!checked[0]||!checked[1]||!checked[2])throw std::runtime_error("Incomplete native HUD evidence");
            lower+=checked[0]+checked[1];upper+=checked[2];++cases;
            std::cout<<"NATIVE_ISM_GAUGE ism="<<ism<<" gauge="<<gauge<<" left="<<checked[0]<<" right="<<checked[1]<<" top="<<checked[2]<<" exact=1\n";
        }
        if(game.machine().cpu.interpreted||game.machine().soundCpu.interpreted)throw std::runtime_error("Interpreter used");
    }
    if(modes.size()!=3)throw std::runtime_error("Original UI did not exercise all three ISMs");
    std::cout<<"HYPER_ISM_METERS cases="<<cases<<" modes="<<modes.size()<<" lower_pixels="<<lower<<" upper_pixels="<<upper<<" private_gauge_assist=1 native_UI_ism_selection=1 native_audio_mixing_excluded=1 interpreted=0/0\n";
    return 0;
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}
