#include "../src/saturn/session.h"
#include "../src/saturn/controls.h"
#include <sodium.h>
#include <iostream>
#include <stdexcept>
using namespace alpha::saturn;
int main(int argc,char** argv){
    if(argc!=3||sodium_init()<0)return 2;
    unsigned checks=0;auto check=[&](bool ok){++checks;if(!ok)throw std::runtime_error("Session check "+std::to_string(checks)+" failed");};
    try{
        constexpr std::uint16_t expected[]{0x80,0x40,0x20,0x10,0x4000,0x2000,0x1000,4,1,2,8,0};
        for(unsigned mask=0;mask<4096;++mask){std::uint16_t result=0;for(unsigned i=0;i<12;++i)if(mask&(1<<i))result|=expected[i];check(buttons(mask)==result);}
        SessionConfig config;config.disc=argv[1];config.save=argv[2];config.paced=false;config.startPaused=true;
        Session session(config);
        auto wait=[&](auto predicate){const auto deadline=std::chrono::steady_clock::now()+std::chrono::seconds(15);for(;;){auto state=session.snapshot();if(!state.error.empty())throw std::runtime_error(state.error);if(predicate(state))return state;if(std::chrono::steady_clock::now()>deadline)throw std::runtime_error("Session acknowledgement timeout");std::this_thread::sleep_for(std::chrono::milliseconds(2));}};
        auto initial=wait([](auto& s){return s.ready&&s.paused;});check(initial.machine.fields==0&&initial.machine.machine_cycles==0);
        session.screen(384);session.controls(0xff,0xff);std::this_thread::sleep_for(std::chrono::milliseconds(50));check(session.snapshot().machine.machine_cycles==0);
        session.controls(0,0);session.pause(false);auto playing=wait([](auto& s){return s.generation>=12;});check(playing.width==384&&playing.height==224&&playing.pixels.size()==384*224);
        session.pause(true);auto paused=wait([](auto& s){return s.paused;});check(paused.machine.compiled_main>0&&!paused.machine.halted);
        session.screen(512);session.controls(0x80,0x40);std::this_thread::sleep_for(std::chrono::milliseconds(120));auto unchanged=session.snapshot();
        check(unchanged.machine.machine_cycles==paused.machine.machine_cycles&&unchanged.generation==paused.generation);
        check(session.snapshot(unchanged.generation).pixels.empty());
        session.pause(false);auto resumed=wait([&](auto& s){return s.generation>paused.generation&&s.width==512;});check(resumed.height==224&&resumed.pixels.size()==512*224);
        session.stop();auto ended=wait([](auto& s){return s.done;});check(ended.error.empty());
        std::cout<<"{\"passed\":true,\"checks\":"<<checks<<",\"paused_guest_unchanged\":true,\"both_canvas_sizes\":true,\"two_player_mapping_combinations\":4096,\"worker_shutdown\":true}\n";
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
