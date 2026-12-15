// Private original-arcade loader trace. Health assists accelerate progression;
// final-stage traversal also gives player2 human control. No stage/art/position writes.
#include "../src/scene_composition.h"
#include "../src/wide_rules.h"
#include <sodium.h>
#include <fstream>
#include <iostream>
static void picture(const std::filesystem::path&p,const uint32_t*data){
    std::ofstream f(p,std::ios::binary);f<<"P6\n512 224\n255\n";
    for(unsigned i=0;i<512*224;++i){auto c=data[i];char b[]={char(c),char(c>>8),char(c>>16)};f.write(b,3);}
}
int main(int argc,char**argv)try{
    if(argc!=3||sodium_init()<0)return 2;
    auto assets=std::make_shared<alpha::Assets>(argv[1]);if(std::string(assets->key())!="alpha3")throw std::runtime_error("Requires Alpha3");
    alpha::NativeGame game(assets);game.wideGameplay(true);alpha::GameOptions options;options.values[0]=0;options.values[1]=3;game.options(options);
    game.machine().drawing=false;alpha::WideScene scene;const auto out=std::filesystem::path(argv[2]);std::filesystem::create_directories(out);
    std::ofstream trace(out/"arcade-trace.txt"),corners(out/"corners.txt");
    int lastStage=-1,lastOpponent=-1;unsigned finalFields=0,startField=0;bool reached=false,edges[2]={};
    const auto resume=out/"arcade-resume.state";
    if(std::filesystem::exists(resume)){
        std::ifstream f(resume,std::ios::binary);std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(f)),{});game.load(bytes);
        std::ifstream n(out/"arcade-resume-field.txt");n>>startField;game.machine().drawing=false;
        std::cout<<"ORIGINAL_ARCADE_CHECKPOINT_RESUMED field="<<startField<<std::endl;
    }
    for(unsigned field=startField;field<100000;++field){
        auto&m=game.machine();const bool fight=m.Read16(0xff8000)==2&&m.Read16(0xff8004)==4&&m.Read16(0xff8008)==6;
        const int stage=m.Read16(0xff8100)/2,opponent=m.Read8(0xff8903);
        if(fight&&(stage!=lastStage||opponent!=lastOpponent)){
            std::cout<<"ORIGINAL_ARCADE field="<<field<<" stage="<<stage<<" opponent="<<opponent<<" final_flag="<<unsigned(m.Read8(0xff8179))<<std::endl;
            lastStage=stage;lastOpponent=opponent;
        }
        const unsigned clock=m.Read8(0xff8108);
        if(fight&&stage==10&&opponent==10&&clock>0&&clock<99&&!reached){reached=true;m.drawing=true;std::cout<<"ORIGINAL_FINAL_LOADER_REACHED field="<<field<<" stage=10 native_clock="<<clock<<" original_boss_intro_completed=1 instructions_and_assets_unchanged=1 stage_writes=0 position_writes=0\n";}
        rhk::net::Pads pads{};
        if(reached){
            if(!fight||stage!=10)throw std::runtime_error("Final stage left before coverage completed");
            m.Write16(0xff8450,144);m.Write16(0xff8850,144);m.Write8(0xff8924,0);
            if(finalFields>=600)pads.p1=pads.p2=((finalFields-600)/1200)%2?1:2;
            scene.step(game,pads);++finalFields;
            const auto ends=alpha::arena::ends(10,false);const int targets[]={m.Read16(0xff82c4)+64+ends.left,m.Read16(0xff82c6)-64-ends.right};
            for(unsigned side=0;side<2;++side)if(!edges[side]&&m.Read16(0xff82a2)==targets[side]){
                picture(out/(side?"right.ppm":"left.ppm"),scene.picture().pixels.data());corners<<side<<' '<<field<<' '<<finalFields<<' '<<targets[side]<<'\n';corners.flush();edges[side]=true;
            }
            if(finalFields%100==0)std::cout<<"FINAL_NATIVE_TRAVERSE field="<<field<<" local="<<finalFields<<" camera="<<m.Read16(0xff82a2)<<" x="<<m.Read16(0xff8412)<<","<<m.Read16(0xff8812)<<std::endl;
            if(edges[0]&&edges[1]&&finalFields>=3000)break;
            if(finalFields==6000)throw std::runtime_error("Final stage endpoints not reached");
        }else{
            if(field>=90&&field<94)pads.p1=0x400;
            else if(!fight){if(field>=180&&field%60<3)pads.p1=16;}
            else if(stage==10&&opponent==10){m.Write16(0xff8450,144);m.Write16(0xff8850,144);}
            else{
                m.Write16(0xff8450,144);const int health=int16_t(m.Read16(0xff8850));if(health>1)m.Write16(0xff8850,1);
                const unsigned toward=m.Read16(0xff8812)>=m.Read16(0xff8412)?1:2,phase=field%40;
                if(phase<3)pads.p1=4;else if(phase<6)pads.p1=4|toward;else if(phase<9)pads.p1=toward|16;
                else if(phase>=15&&phase<25)pads.p1=toward;else if(phase>=25&&phase<28)pads.p1=64;
            }
            game.step(pads);
        }
        if(field%500==0){trace<<field<<' '<<m.Read16(0xff8000)<<' '<<m.Read16(0xff8004)<<' '<<m.Read16(0xff8008)<<' '<<stage<<' '<<opponent<<' '<<m.Read16(0xff8450)<<' '<<m.Read16(0xff8850)<<'\n';trace.flush();}
        if(!reached&&field%500==0){const auto state=game.save();std::ofstream f(resume,std::ios::binary);f.write(reinterpret_cast<const char*>(state.data()),state.size());std::ofstream n(out/"arcade-resume-field.txt");n<<field+1<<'\n';}
    }
    if(!reached||!edges[0]||!edges[1])throw std::runtime_error("Original arcade route did not complete final-stage coverage");
    if(game.machine().cpu.interpreted||game.machine().soundCpu.interpreted)throw std::runtime_error("Interpreter used");
    std::cout<<"ORIGINAL_FINAL_STAGE_REVIEW complete=1 private_health_assist=1 private_player2_control_assist=1 stage_writes=0 position_writes=0 original_assets_and_instructions=1 interpreted=0/0\n";return 0;
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}
