// Private original-input stage/HUD review, using the Windows player's scene path.
#include "../src/scene_composition.h"
#include "../src/wide_rules.h"
#include <sodium.h>
#include <fstream>
#include <iostream>
#include <map>
#include <sstream>

static bool lowerHud(uint32_t,uint16_t attributes){
    const unsigned set=attributes&31;
    return (set>=0x15&&set<=0x18)||(set>=0x1a&&set<=0x1f);
}
static void picture(const std::filesystem::path&path,const uint32_t*data,int width){
    std::ofstream file(path,std::ios::binary);file<<"P6\n"<<width<<" 224\n255\n";
    for(int i=0;i<width*224;++i){auto c=data[i];char rgb[]={char(c),char(c>>8),char(c>>16)};file.write(rgb,3);}
    if(!file)throw std::runtime_error("Capture failed");
}
int main(int argc,char**argv)try{
    if(argc<4||sodium_init()<0)return 2;
    bool original=false,finalStage=false,stageSet=false;int expectedStage=-1;unsigned walkBegin=2200,fields=4000;
    for(int i=4;i<argc;++i){std::string_view flag=argv[i];if(flag=="--original")original=true;
        else if(flag=="--stage"&&i+1<argc)expectedStage=std::stoi(argv[++i]);
        else if(flag=="--walk-begin"&&i+1<argc)walkBegin=std::stoul(argv[++i]);
        else if(flag=="--frames"&&i+1<argc)fields=std::stoul(argv[++i]);
        else if(flag=="--final-stage")finalStage=true;
        else throw std::runtime_error("Unknown review option");}
    auto assets=std::make_shared<alpha::Assets>(argv[1]);
    if(std::string(assets->key())!="alpha3")throw std::runtime_error("Requires original Alpha3 assets");
    if(finalStage){
        // Private stage-viewer fixture: fork one checked DATA byte before the
        // original match maker/asset loader runs. The source files and native
        // instructions are untouched. Never describe this as ordinary selection.
        constexpr std::array<uint8_t,6> lookup{0x41,0xf9,0,0x0a,0x3a,0x50};
        constexpr std::array<uint8_t,32> stages{0,1,2,3,4,5,6,7,8,9,21,11,12,13,14,15,16,17,0,17,0,21,22,0,24,25,26,27,28,29,21,21};
        auto&program=assets->rom.program;
        if(!std::equal(lookup.begin(),lookup.end(),program.begin()+0x4acf6))throw std::runtime_error("Native stage lookup instruction changed");
        for(unsigned i=0;i<stages.size();++i)if(program[(0xa3a50+i)^1]!=stages[i])throw std::runtime_error("Original character/stage table changed");
        program[0xa3a5b]=10;assets->rom.opcodes[0xa3a5b]=10;stageSet=true;
        std::string signature(assets->identity.begin(),assets->identity.end());signature+="PRIVATE_FINAL_STAGE_TABLE_A3A5B_21_TO_10";
        crypto_hash_sha256(assets->identity.data(),reinterpret_cast<const uint8_t*>(signature.data()),signature.size());
        std::cout<<"PRIVATE_FINAL_STAGE_LOOKUP data_byte=A3A5B old=21 new=10 source_files_unchanged=1 instructions_unchanged=1 private_asset_identity=1\n";
    }
    alpha::NativeGame game(assets);game.wideGameplay(!original);alpha::WideScene scene;
    const auto out=std::filesystem::path(argv[3]);std::filesystem::create_directories(out);
    std::map<unsigned,rhk::net::Pads> script;std::ifstream inputs(argv[2]);
    if(!inputs)throw std::runtime_error("Missing input script");
    std::string text;while(std::getline(inputs,text)){std::istringstream row(text);unsigned f;uint64_t a,b;if(row>>f>>std::hex>>a>>b)script[f]={a,b};}
    std::ofstream trace(out/"trace.txt"),corners(out/"corners.txt");
    rhk::net::Pads pads{};unsigned fighting=0,checks=0;uint64_t hudPixels=0;
    int first=10000,last=-10000,previous=0,maxStep=0;bool wasFight=false,recorded[2]={};
    if(fields<walkBegin+1600)throw std::runtime_error("Insufficient traversal window");
    for(unsigned f=0;f<fields;++f){
        if(auto it=script.find(f);it!=script.end())pads=it->second;
        if(f>=walkBegin)pads.p1=pads.p2=f<walkBegin+800?2:1;
        auto&m=game.machine();const bool audit=!original&&f>=walkBegin&&f%100==0;
        std::array<uint32_t,384*24> hud{};
        auto inspect=[&](int y){
            if(y<200)return;auto&v=m.video;auto wide=v.wide;auto place=v.placeObject;auto panel=v.panelObject;
            auto layers=v.layerMask,layerMarks=v.markLayers;bool marks=v.markObjects;
            v.wide={};v.layerMask=1;v.markLayers=0;v.markObjects=true;v.panelObject=lowerHud;
            v.placeObject=[](uint32_t t,uint16_t a,int&,int&){return lowerHud(t,a);};
            v.RenderLine(y,hud.data()+(y-200)*384);
            v.wide=wide;v.placeObject=place;v.panelObject=panel;v.layerMask=layers;v.markLayers=layerMarks;v.markObjects=marks;
        };
        scene.step(game,pads,audit?std::function<void(int)>(inspect):std::function<void(int)>{});
        const bool fight=m.Read16(0xff8000)==2&&m.Read16(0xff8004)==4&&m.Read16(0xff8008)==6;
        const int stage=m.Read16(0xff8100)/2,camera=m.Read16(0xff82a2);
        const auto ends=alpha::arena::ends(stage,false);
        if(fight){
            if(expectedStage>=0&&stage!=expectedStage)throw std::runtime_error("Selection loaded stage"+std::to_string(stage)+" instead of"+std::to_string(expectedStage));
            ++fighting;first=std::min(first,camera);last=std::max(last,camera);
            if(wasFight)maxStep=std::max(maxStep,std::abs(camera-previous));previous=camera;
            if(f>=walkBegin){
                if(m.Read8(0xff8524)||m.Read8(0xff8924))throw std::runtime_error("Traversal requires two original human players");
                const int targets[]={m.Read16(0xff82c4)+(original?0:ends.wing+ends.left),m.Read16(0xff82c6)-(original?0:ends.wing+ends.right)};
                for(int side=0;side<2;++side)if(!recorded[side]&&camera==targets[side]){
                    picture(out/(side?"right.ppm":"left.ppm"),original?m.Picture():scene.picture().pixels.data(),original?384:512);
                    corners<<side<<' '<<f<<' '<<camera<<' '<<stage<<'\n';corners.flush();recorded[side]=true;
                }
            }
            if(audit){
                unsigned checked[2]={};
                for(int y=200;y<224;++y)for(int x=0;x<384;++x)if(hud[(y-200)*384+x]&0x40000000){
                    const int dest=x+64+(x<192?-ends.wing:ends.wing);const auto actual=scene.picture().pixels[y*512+dest];
                    if(!(scene.hudPixels()[y*512+dest]&0x40000000)||(actual&0xffffff)!=(hud[(y-200)*384+x]&0xffffff)){
                        picture(out/("missing-meter-"+std::to_string(f)+".ppm"),scene.picture().pixels.data(),512);
                        throw std::runtime_error("Independent live meter mismatch at"+std::to_string(f)+":"+std::to_string(x)+","+std::to_string(y));
                    }++checked[x>=192];
                }
                if(!checked[0]||!checked[1])throw std::runtime_error("Incomplete native lower-HUD oracle");
                hudPixels+=checked[0]+checked[1];++checks;
            }
        }wasFight=fight;
        if(f%100==0){trace<<f<<' '<<m.Read16(0xff8000)<<' '<<m.Read16(0xff8004)<<' '<<m.Read16(0xff8008)<<' '<<stage<<' '<<camera<<' '<<m.Read16(0xff82c4)<<' '<<m.Read16(0xff82c6)<<' '<<scene.stageLines()<<' '<<unsigned(m.Read8(0xff8503))<<' '<<unsigned(m.Read8(0xff8903))<<'\n';trace.flush();}
        if(f==1100||f==walkBegin||f==walkBegin+200||f==walkBegin+700||f==walkBegin+1200||f==fields-100)picture(out/(std::to_string(f)+".ppm"),original?m.Picture():scene.picture().pixels.data(),original?384:512);
    }
    if(!fighting||game.machine().cpu.interpreted||game.machine().soundCpu.interpreted)throw std::runtime_error("No native battle or interpreter used");
    if(finalStage&&!stageSet)throw std::runtime_error("Final-only stage was not exercised");
    std::cout<<"ALPHA3_REFERENCE fields="<<fields<<" walk_begin="<<walkBegin<<" fight_fields="<<fighting<<" camera="<<first<<".."<<last<<" max_camera_step="<<maxStep<<" original="<<original<<" meter_checks="<<checks<<" exact_meter_pixels="<<hudPixels<<" interpreted=0/0 position_assist=0\n";
    return 0;
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}
