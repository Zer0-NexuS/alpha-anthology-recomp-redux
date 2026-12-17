// Dynamic wall/jump and transition replay; original controller path, private life assist.
#define main existingHyperMaxSelectionMain
#include "hyper_max_select.cpp"
#undef main
#include <chrono>

int main(int argc,char **argv) try {
    if(argc!=6||sodium_init()<0)return 2;
    auto assets=std::make_shared<alpha::Assets>(argv[1]);
    const Path out=argv[2];const unsigned pick=std::stoul(argv[3]),side=std::stoul(argv[4]);
    const bool wide=std::string_view(argv[5])=="wide";
    check(pick<=4&&side<2,"Invalid dynamic corner fixture");
    std::filesystem::create_directories(out);Match match(assets,wide);match.start();
    const Fighter *chosen=pick?&fighters[pick-1]:nullptr;
    match.point(side?std::array<const Fighter*,2>{nullptr,chosen}:std::array<const Fighter*,2>{chosen,nullptr});
    auto &m=match.board();unsigned tick=0;
    std::ofstream log(out/"fields.csv"),region(out/"right-row78.rgb",std::ios::binary);
    log<<"field,label,draw,main,sub,part,phase,p1,p2,camera,p1x,p2x,p1y,p2y,milliseconds,new_lists,new_tiles,missing,truncated\n";
    const auto advance=[&](rhk::net::Pads pads,const char *label,bool draw,bool capture){
        m.Write16(0xff8450,144);m.Write16(0xff8850,144);
        const auto lists=match.game.resourceMap().lists,tiles=match.game.resourceMap().tiles;
        m.drawing=draw;
        const auto began=std::chrono::steady_clock::now();
        if(draw)match.scene.step(match.game,pads);else match.game.step(pads);
        const double elapsed=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-began).count();
        m.drawing=false;
        log<<tick<<','<<label<<','<<draw<<','<<m.Read16(0xff8000)<<','<<m.Read16(0xff8004)<<','<<m.Read16(0xff8008)<<','<<m.Read16(0xff800c)<<','<<match.fighter(0)<<','<<match.fighter(1)<<','<<m.Read16(0xff82a2)<<','<<match.position(0)<<','<<match.position(1)<<','<<int16_t(m.Read16(0xff8416))<<','<<int16_t(m.Read16(0xff8816))<<','<<elapsed<<','<<match.game.resourceMap().lists-lists<<','<<match.game.resourceMap().tiles-tiles<<','<<match.game.resourceMap().missing<<','<<match.game.resourceMap().truncated<<'\n';
        if(draw){
            const auto pixels=wide?match.scene.picture().pixels:alpha::ReadAuthenticFrame(match.game,&match.scene);
            const int width=wide?512:384;
            for(int y=62;y<94;++y)for(int x=width/2;x<width;++x){
                const auto pixel=pixels[y*width+x];const char rgb[]{char(pixel),char(pixel>>8),char(pixel>>16)};region.write(rgb,3);
            }
            if(capture)writeFrame(out/(std::to_string(tick)+"-"+label+".ppm"),pixels,width);
        }
        ++tick;
    };
    unsigned live=0;
    for(unsigned n=0;n<900&&live<150;++n){
        const rhk::net::Pads confirm=n%42<4?rhk::net::Pads{kPunch1,kPunch1}:rhk::net::Pads{};
        advance(confirm,"enter",true,n%30==0);
        if(match.screen(6,4)&&m.Read16(0xff800c)==4)++live;
    }
    check(live==150,"Dynamic corner fixture failed to enter a live round");
    const unsigned selected=chosen?chosen->id:0;
    if(chosen)check(match.fighter(side)==selected,"Dynamic fixture selected a different added fighter");
    for(unsigned wall=0;wall<2;++wall){
        const unsigned direction=wall?kRight:kLeft;
        for(unsigned n=0;n<(wall?1000u:600u);++n)advance({direction,direction},wall?"walk-right":"walk-left",false,false);
        for(unsigned n=0;n<40;++n){
            const rhk::net::Pads jump=n<3?(side?rhk::net::Pads{0,kUp}:rhk::net::Pads{kUp,0}):rhk::net::Pads{};
            advance(jump,wall?"right-jump":"left-jump",true,n%2==0);
        }
    }
    // A genuine strike must trigger the original KO; setting HP to zero alone
    // does not run that state transition. Retain both the KO and result phases.
    m.Write16(side?0xff8450:0xff8850,1);
    unsigned postAt=0,resultAt=0;
    for(unsigned n=0;n<6000;++n){
        rhk::net::Pads pads{};
        if(match.screen(6,4)){
            const unsigned buttons=(side?unsigned(kLeft):unsigned(kRight))|(n%32<4?unsigned(kPunch3):0);
            (side?pads.p2:pads.p1)=buttons;
        }
        const bool draw=n<600||m.Read16(0xff8004)==14||n%12==0;
        const unsigned lists=match.game.resourceMap().lists;
        m.drawing=draw;const auto before=std::chrono::steady_clock::now();
        if(draw)match.scene.step(match.game,pads);else match.game.step(pads);
        const auto elapsed=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-before).count();m.drawing=false;
        log<<tick++<<",exit,"<<draw<<','<<m.Read16(0xff8000)<<','<<m.Read16(0xff8004)<<','<<m.Read16(0xff8008)<<','<<m.Read16(0xff800c)<<','<<match.fighter(0)<<','<<match.fighter(1)<<','<<m.Read16(0xff82a2)<<','<<match.position(0)<<','<<match.position(1)<<','<<int16_t(m.Read16(0xff8416))<<','<<int16_t(m.Read16(0xff8816))<<','<<elapsed<<','<<match.game.resourceMap().lists-lists<<",0,"<<match.game.resourceMap().missing<<','<<match.game.resourceMap().truncated<<'\n';
        if(match.screen(8,4)&&!postAt)postAt=n+1;
        if(m.Read16(0xff8000)==2&&m.Read16(0xff8004)==14&&m.Read16(0xff8008)>=4&&!resultAt)resultAt=n+1;
        if(draw&&(n%120==0||(resultAt&&n<resultAt+8))){const auto pixels=wide?match.scene.picture().pixels:alpha::ReadAuthenticFrame(match.game,&match.scene);writeFrame(out/(std::to_string(tick)+"-exit.ppm"),pixels,wide?512:384);}
        if(resultAt&&n>resultAt+180)break;
    }
    check(postAt&&resultAt,"Original KO/result transition was not reached");
    check(!m.cpu.interpreted&&!m.soundCpu.interpreted,"Dynamic fixture used interpreted code");
    std::cout<<"HYPER_MAX_DYNAMIC_PASS fighter="<<(chosen?chosen->name:"original")<<" side="<<side<<" wide="<<wide<<" fields="<<tick<<" post="<<postAt<<" result="<<resultAt<<" interpreted=0/0\n";
}catch(const std::exception &error){std::cerr<<error.what()<<'\n';return 1;}
