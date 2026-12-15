// Private arcade score-flow check. Ordinary selection starts the game. Health
// assistance lets the original timer decide two rounds in favor of player one.
#include "../src/publicity/game_data.h"
#include "../src/publicity/widescreen.h"
#include <cstdio>

int main(int argc, char** argv) try {
    if(argc!=3)return 2;
    const auto game=alpha::publicity::load(argv[1],false);
    cps2recomp::Machine machine(game);
    machine.cpuMode=cps2recomp::M68K::Mode::Native;
    machine.soundMode=cps2recomp::Z80::Mode::Native;
    machine.ownPicture=false;
    machine.Reset();
    machine.nativeVideo.recording=true;
    alpha::publicity::Widescreen widescreen;
    unsigned assistedRounds=0,activeFields=0,fadeField=0,resultField=0,nextMatch=0;
    std::ofstream trace(argv[2]);
    trace<<"frame,main,step,part,sub,sound_high,sound_low,stage,p1_character,p2_character\n";
    for(unsigned field=0;field<17500;++field){
        const auto main=machine.Read16(0xff8000), step=machine.Read16(0xff8004);
        const auto part=machine.Read16(0xff8008), sub=machine.Read16(0xff800c);
        unsigned pad=0;
        if(field>=2100&&field<2110)pad=1<<10;
        if((field>=2300&&field<2310)||(field>=2500&&field<2510))pad=1<<4;
        for(unsigned press:{2180,2210,2240})if(field>=press&&field<press+4)pad=1;
        if(field>=2800&&part!=4&&field%60<10)pad=(1<<4)|(1<<7);
        machine.players[0]=pad;
        if(main==2&&step==4&&part==4&&sub==2){
            if(++activeFields==1)++assistedRounds;
            if(assistedRounds<=2){
                machine.Write16(0xff8440,0x90);
                machine.Write16(0xff8840,0x20);
            }
        } else activeFields=0;
        widescreen.beforeFrame(machine,true);
        machine.RunFrame();
        machine.audio.clear();
        const unsigned high=machine.Read(uint16_t(0xf00a)),low=machine.Read(uint16_t(0xf008));
        if(high==0xf9&&assistedRounds==2)fadeField=field+1;
        if(assistedRounds==2&&main==2&&step==4&&part==4&&sub>=4&&!resultField)resultField=field+1;
        if(resultField&&main==2&&step==4&&part==2&&!nextMatch)nextMatch=field+1;
        if(field>=3000)trace<<field+1<<','<<main<<','<<step<<','<<part<<','<<sub<<','<<high<<','<<low<<','
            <<machine.Read16(0xffae00)/2<<','<<unsigned(machine.Read8(0xff84a2))<<','<<unsigned(machine.Read8(0xff88a2))<<'\n';
        if(nextMatch&&field>nextMatch+60)break;
    }
    std::printf("PUBLICITY_RESULTS rounds=%u result_field=%u fade_F9_field=%u next_match=%u interpreted=%llu/%llu opponent_health_assisted=true\n",
        assistedRounds,resultField,fadeField,nextMatch,(unsigned long long)machine.cpu.interpreted,(unsigned long long)machine.soundCpu.interpreted);
    return assistedRounds==2&&resultField&&nextMatch&&!machine.cpu.interpreted&&!machine.soundCpu.interpreted?0:1;
}catch(const std::exception& error){std::fprintf(stderr,"PUBLICITY_RESULTS_ERROR %s\n",error.what());return 1;}
