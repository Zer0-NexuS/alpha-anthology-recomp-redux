// Actual controller replay comparing the indexed and original object scans.
#define main unusedHyperSelectionMain
#include "hyper_max_select.cpp"
#undef main
#include <chrono>

int main(int argc,char **argv) try {
    if(argc!=6||sodium_init()<0)return 2;
    const unsigned pick=std::stoul(argv[3]),side=std::stoul(argv[4]);
    const bool wide=std::string_view(argv[5])=="wide";
    check(pick<=4&&side<2,"Invalid indexed replay selection");
    const Path out=argv[2];std::filesystem::create_directories(out);
    auto assets=std::make_shared<alpha::Assets>(argv[1]);
    Match current(assets,wide),reference(assets,wide);
    current.start();const auto* chosen=pick?&fighters[pick-1]:nullptr;
    current.point(side?std::array<const Fighter*,2>{nullptr,chosen}:std::array<const Fighter*,2>{chosen,nullptr});
    reference.game.load(current.game.save());
    unsigned tick=0,pictures=0,live=0;bool post=false,result=false;
    std::ofstream trace(out/"fields.csv");
    trace<<"field,label,draw,main,sub,part,phase,selected_x,other_x,camera,selected_y,original_ms,indexed_ms\n";
    auto step=[&](rhk::net::Pads pads,const char* label,bool draw,bool capture,bool lifeAssist){
        if(lifeAssist)for(auto* match:{&current,&reference})for(auto base:player)match->board().Write16(base+0x50,144);
        rhk::net::Output oldOutput,newOutput;double oldMs=0,newMs=0;
        const auto run=[&](Match& match,bool indexed,rhk::net::Output& output,double& ms){
            match.board().video.indexObjectRows=indexed;match.board().drawing=draw;
            const auto before=std::chrono::steady_clock::now();
            output=draw?match.scene.step(match.game,pads):match.game.step(pads);
            ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-before).count();
            match.board().drawing=false;
        };
        if(tick&1){run(current,true,newOutput,newMs);run(reference,false,oldOutput,oldMs);}
        else {run(reference,false,oldOutput,oldMs);run(current,true,newOutput,newMs);}
        check(oldOutput.audio==newOutput.audio&&oldOutput.effects==newOutput.effects,"Indexed replay changed audio/effects");
        if(draw){
            const auto old=wide?reference.scene.picture().pixels:alpha::ReadAuthenticFrame(reference.game,&reference.scene);
            const auto now=wide?current.scene.picture().pixels:alpha::ReadAuthenticFrame(current.game,&current.scene);
            check(old==now,"Indexed replay changed rendered pixels");++pictures;
            if(capture)writeFrame(out/(std::to_string(tick)+"-"+label+".ppm"),now,wide?512:384);
        }
        if(tick%71==0)check(current.game.save()==reference.game.save(),"Indexed replay changed saved machine state");
        auto& m=current.board();
        trace<<tick++<<','<<label<<','<<draw<<','<<m.Read16(0xff8000)<<','<<m.Read16(0xff8004)<<','<<m.Read16(0xff8008)<<','<<m.Read16(0xff800c)<<','<<current.position(side)<<','<<current.position(1-side)<<','<<m.Read16(0xff82a2)<<','<<int16_t(m.Read16(player[side]+0x16))<<','<<oldMs<<','<<newMs<<'\n';
    };
    for(unsigned n=0;n<1200&&live<150;++n){step(n%42<4?rhk::net::Pads{kPunch1,kPunch1}:rhk::net::Pads{},"enter",true,n%30==0,true);if(current.screen(6,4)&&current.board().Read16(0xff800c)==4)++live;}
    check(live==150,"Indexed replay did not enter a native round");
    if(chosen)check(current.fighter(side)==chosen->id,"Indexed replay selected a different actor");
    for(unsigned wall=0;wall<2;++wall){
        const unsigned direction=wall?kRight:kLeft,opposite=wall?kLeft:kRight;
        for(unsigned n=0;n<(wall?1000u:600u);++n)step({direction,direction},"travel",false,false,true);
        // Cross the other actor through an ordinary diagonal jump, then keep
        // the selected actor against the outer wall on either player side.
        for(unsigned n=0;n<40;++n){rhk::net::Pads pads{opposite,opposite};(side?pads.p2:pads.p1)=direction|(n<3?unsigned(kUp):0);step(pads,"cross",false,false,true);}
        for(unsigned n=0;n<80;++n){rhk::net::Pads pads{opposite,opposite};(side?pads.p2:pads.p1)=direction;step(pads,"wall",false,false,true);}
        for(unsigned n=0;n<40;++n){rhk::net::Pads pads{};(side?pads.p2:pads.p1)=direction|(n<3?unsigned(kUp):0)|(n==18?unsigned(kPunch3):0);step(pads,wall?"right-jump":"left-jump",true,n%2==0,true);}
        const auto saved=current.game.save();current.game.load(saved);reference.game.load(saved);
    }
    for(auto* match:{&current,&reference})match->board().Write16(player[1-side]+0x50,1);
    unsigned resultFields=0;
    for(unsigned n=0;n<6500&&resultFields<500;++n){
        rhk::net::Pads pads{};
        if(current.screen(6,4))(side?pads.p2:pads.p1)=(current.position(side)<current.position(1-side)?unsigned(kRight):unsigned(kLeft))|(n%32<4?unsigned(kPunch3):0);
        else if(resultFields>120&&n%12<4)pads={kDown,kDown};
        const bool draw=n<90||current.screen(8,4)||current.board().Read16(0xff8004)==14||n%12==0;
        step(pads,"exit",draw,draw&&(n%60==0||resultFields==90||resultFields==480),false);
        post|=current.screen(8,4);
        if(current.board().Read16(0xff8004)==14&&current.board().Read16(0xff8008)>=4){result=true;++resultFields;}
    }
    check(post&&result&&resultFields==500,"Indexed replay missed the original KO/result flow");
    check(!current.board().cpu.interpreted&&!current.board().soundCpu.interpreted,"Indexed replay used interpreter");
    std::cout<<"HYPER_MAX_INDEX_REPLAY_PASS fighter="<<(chosen?chosen->name:"original")<<" side="<<side<<" wide="<<wide<<" fields="<<tick<<" identical_pictures="<<pictures<<" audio_identical=true state_identical=true\n";
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
