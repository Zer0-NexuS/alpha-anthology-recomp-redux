// Timeout diagnostic: original timer and result logic; explicit starting-life/clock fixture.
#define main existingHyperMaxSelectionMain
#include "hyper_max_select.cpp"
#undef main

int main(int argc,char **argv) try {
    if(argc!=5||sodium_init()<0)return 2;
    const unsigned human=std::stoul(argv[3]);const bool humanWins=std::string_view(argv[4])=="win";
    check(human<2,"Invalid human side");
    auto assets=std::make_shared<alpha::Assets>(argv[1]);Match match(assets,true);auto &m=match.board();
    const Path out=argv[2];std::filesystem::create_directories(out);
    auto options=match.game.hyperOptions();options.values[1]=0;match.game.hyperOptions(options);
    std::vector<uint8_t> table;{std::ifstream f(assets->hyperAudioDirectory/"commands.bin",std::ios::binary);table.assign(std::istreambuf_iterator<char>(f),{});}
    std::ofstream commands(out/"commands.csv"),trace(out/"fields.csv"),audio(out/"audio.s16",std::ios::binary);
    commands<<"field,main,sub,part,phase,p1hp,p2hp,command,kind,index,flags,target,param\n";
    unsigned field=0;auto original=m.resourceWrite;
    m.resourceWrite=[&](uint32_t at,uint16_t value,uint16_t mask){
        if(at==0x61801e&&(mask&0xff)&&(value&0xff)!=0xff){
            unsigned cmd=(m.soundRam[0]<<8)|m.soundRam[1];const unsigned offset=cmd*8;
            commands<<field<<','<<m.Read16(0xff8000)<<','<<m.Read16(0xff8004)<<','<<m.Read16(0xff8008)<<','<<m.Read16(0xff800c)
                <<','<<int16_t(m.Read16(0xff8450))<<','<<int16_t(m.Read16(0xff8850))<<','<<std::hex<<cmd
                <<','<<(offset<table.size()?unsigned(table[offset]&127):255)<<','<<(offset+4<table.size()?unsigned(table[offset+4]):255)
                <<','<<(offset+6<table.size()?unsigned(table[offset+6]):255)<<','<<unsigned(m.soundRam[2])<<','<<((m.soundRam[3]<<8)|m.soundRam[4])<<std::dec<<'\n';
        }
        return original&&original(at,value,mask);
    };
    std::array<uint8_t,2> control{};control[1-human]=1;match.start(control);
    std::array<const Fighter*,2> picks{};picks[human]=human?&maki:&yun;match.point(picks);
    const rhk::net::Pads confirm{human==0?unsigned(kPunch1):0,human==1?unsigned(kPunch1):0};
    for(unsigned n=0;n<30&&!match.screen(6,4);++n)match.press(confirm,38);
    check(match.screen(6,4),"The ordinary selection did not reach battle");
    for(unsigned n=0;n<600&&m.Read16(0xff800c)<4;++n)match.fields(1);
    match.fields(270);match.capture(out/"before-fixture.ppm");
    const unsigned loser=humanWins?1-human:human;
    m.Write16(player[loser]+0x50,72);m.Write16(player[1-loser]+0x50,144);m.Write8(0xff8108,1);bool armed=true; // Explicit timer fixture.
    trace<<"field,main,sub,part,phase,p1hp,p2hp,peak,energy\n";
    std::array<unsigned,4> previous{};unsigned resultAt=0,postAt=0;
    for(field=1;field<16000;++field){
        rhk::net::Pads pads{};
        const bool active=match.screen(6,4)&&m.Read16(0xff800c)==4;
        if(active&&!armed){m.Write16(player[loser]+0x50,72);m.Write16(player[1-loser]+0x50,144);m.Write8(0xff8108,1);armed=true;}
        if(!active)armed=false;
        if(false){
            const unsigned bits=(human?unsigned(kLeft):unsigned(kRight))|((field%32)<4?unsigned(kPunch3):0);
            (human?pads.p2:pads.p1)=bits;
        }
        const bool capture=field%120==0||m.Read16(0xff8008)==8;
        m.drawing=capture;const auto output=capture?match.scene.step(match.game,pads):match.game.step(pads);
        unsigned peak=0;uint64_t energy=0;for(auto sample:output.audio){peak=std::max(peak,unsigned(std::abs(int(sample))));energy+=int64_t(sample)*sample;}
        audio.write(reinterpret_cast<const char*>(output.audio.data()),output.audio.size()*2);
        const std::array<unsigned,4> state{m.Read16(0xff8000),m.Read16(0xff8004),m.Read16(0xff8008),m.Read16(0xff800c)};
        trace<<field;for(auto n:state)trace<<','<<n;trace<<','<<int16_t(m.Read16(0xff8450))<<','<<int16_t(m.Read16(0xff8850))<<','<<peak<<','<<energy<<'\n';
        if(capture&&(state!=previous||field%120==0))writeFrame(out/(std::to_string(field)+".ppm"),match.scene.picture().pixels,512);
        if(state[0]==2&&state[1]==4&&state[2]==8&&!postAt)postAt=field;
        if(state[0]==2&&state[1]==14&&state[2]>=4&&!resultAt)resultAt=field;
        previous=state;
        if(resultAt&&field>resultAt+1200)break;
    }
    m.resourceWrite=original;
    std::cout<<"POSTMATCH human="<<human<<" expected="<<argv[4]<<" post="<<postAt<<" result="<<resultAt<<" fields="<<field
        <<" interpreted="<<m.cpu.interpreted<<'/'<<m.soundCpu.interpreted<<'\n';
    const int finalHuman=int16_t(m.Read16(player[human]+0x50)),finalCom=int16_t(m.Read16(player[1-human]+0x50));
    check(humanWins?(finalHuman>finalCom&&finalCom>0):(finalHuman<finalCom&&finalHuman>0),"The native timer did not produce the requested positive-life result");
    check(postAt&&resultAt&&!m.cpu.interpreted&&!m.soundCpu.interpreted,"Post-match route incomplete");
}catch(const std::exception &e){std::cerr<<e.what()<<'\n';return 1;}
