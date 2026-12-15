// Isolated original sound-driver compiler check. Optional exact original AICA
// state restoration; this does not boot the game or restore a complete machine.
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <map>
#include <stdexcept>
#include <string>
#include "dream/runtime/aica/aica.h"
#include "dream/runtime/system.h"
#include "naomi_aica_fixture.h"
#ifdef ALPHA_ARM_AOT
#include "arm_driver.h"
#endif

namespace {
using A=dream::aica::Aica;
struct Rig {
    dream::System sys{dream::mem::DcMemory::Hardware::Naomi};
    A aica{sys.sched,sys.holly,sys.memory};
    explicit Rig(const char* path) {
        std::ifstream file(path,std::ios::binary|std::ios::ate);
        if(!file||file.tellg()!=0x40000)throw std::runtime_error("expected 256 KiB observed driver snapshot");
        file.seekg(0);file.read(reinterpret_cast<char*>(sys.memory.aram()),0x40000);
        if(!file)throw std::runtime_error("short driver input");
    }
    void release() { aica.write(A::kRegBase+A::kArmRst,0,4); }
    void restore(const char* path) {
        const auto f=alpha::naomi::fixture::load(path);
        std::memcpy(sys.memory.aram(),f.aram.data(),f.aram.size());
        aica.restore_state(f.state);
        if(aica.save_state()!=f.state)throw std::runtime_error("AICA entry state did not restore exactly");
    }
};
std::map<unsigned,unsigned> trace;
void observe(void*,unsigned pc,unsigned opcode) {
    if(pc&3u||pc>=0x40000)throw std::runtime_error("trace target outside observed driver snapshot");
    auto [it,inserted]=trace.emplace(pc,opcode);
    if(!inserted&&it->second!=opcode)throw std::runtime_error("observed self-modifying ARM code");
}
void same(Rig& a,Rig& b) {
    auto& x=a.aica.arm;auto& y=b.aica.arm;
    if(x.cpsr()!=y.cpsr()||x.cycle_balance()!=y.cycle_balance()||
       x.mode()!=y.mode()||x.enabled()!=y.enabled()||x.intreq_l()!=y.intreq_l()||
       x.intreq_m()!=y.intreq_m()||x.instructions!=y.instructions||x.fiqs!=y.fiqs||
       x.swis!=y.swis||x.undefined_ops!=y.undefined_ops)
        throw std::runtime_error("ARM state/cycle mismatch");
    for(unsigned i=0;i<dream::aica::RN_ARM_REG_COUNT;++i)
        if(x.reg(i)!=y.reg(i))throw std::runtime_error("ARM register mismatch");
    if(std::memcmp(a.sys.memory.aram(),b.sys.memory.aram(),0x800000))
        throw std::runtime_error("ARM sound RAM mismatch");
    if(a.aica.save_state()!=b.aica.save_state())
        throw std::runtime_error("AICA full execution state mismatch");
    if(a.aica.last_left!=b.aica.last_left||a.aica.last_right!=b.aica.last_right)
        throw std::runtime_error("AICA stereo output mismatch");
}
}

int check_driver(int argc,char** argv) {
    if(argc!=4&&argc!=6)return 2;
    const unsigned ticks=std::stoul(argv[3]);
    if(!ticks||ticks>100000)throw std::runtime_error("bounded sample count required");
    Rig run(argv[1]);
#ifdef ALPHA_ARM_AOT
    run.aica.arm.set_native_executor(&alpha::naomi::arm_driver);
#ifndef DREAM_ARM7_NATIVE_ONLY
    Rig reference(argv[1]);
    if(argc==6)reference.restore(argv[4]);else reference.release();
#endif
#else
    run.aica.arm.observe_instructions(&observe,nullptr);
#endif
    if(argc==6)run.restore(argv[4]);else run.release();
    std::vector<std::int16_t> stereo;
    if(argc==6)run.aica.on_sample=[&](auto l,auto r){stereo.push_back(l);stereo.push_back(r);};
    unsigned completed=0;
    try {
        for(;completed<ticks;++completed) {
            run.aica.sample_tick();
#if defined(ALPHA_ARM_AOT) && !defined(DREAM_ARM7_NATIVE_ONLY)
            reference.aica.sample_tick();
            if(completed%64==0||completed+1==ticks)same(run,reference);
#endif
        }
    }catch(const std::exception& e) {
        std::fprintf(stderr,"ARM_STOP reason=%s pc=%08x completed=%u\n",e.what(),run.aica.arm.next_pc(),completed);
        return 1;
    }
    // Successful-run counters exclude the deliberately rejected attempts below.
    const auto instructions=run.aica.arm.instructions;
    const auto compiled=run.aica.arm.compiled_instructions;
    const auto interpreted=run.aica.arm.interpreted_instructions;
#ifndef ALPHA_ARM_AOT
    std::ofstream output(argv[2]);
    output<<"{\n";bool first=true;
    for(auto [pc,opcode]:trace) {
        char row[80];std::snprintf(row,sizeof row,"%s\"0x%08x\":\"0x%08x\"",first?"":",\n",pc,opcode);
        output<<row;first=false;
    }
    output<<"\n}\n";
    output.flush();
    if(!output)throw std::runtime_error("trace output failed");
#endif
    if(argc==6) {
        const auto expected=alpha::naomi::fixture::load(argv[5]);
        const auto actual=run.aica.save_state();
        const auto x=alpha::naomi::fixture::canonical(actual.arm);
        const auto y=alpha::naomi::fixture::canonical(expected.state.arm);
        bool ok=true;
        if(x!=y) {
            ok=false;std::fprintf(stderr,"ORIGINAL_ARM_MISMATCH clocks=%d/%d pc=%08x/%08x flags=%x/%x\n",x.cycle_balance,y.cycle_balance,x.registers[46],y.registers[46],x.nzcv,y.nzcv);
            for(unsigned i=0;i<50;++i)if(x.registers[i]!=y.registers[i])std::fprintf(stderr,"register[%u]=%08x expected=%08x\n",i,x.registers[i],y.registers[i]);
        }
        if(actual.registers!=expected.state.registers) {
            ok=false;unsigned count=0;
            for(unsigned i=0;i<0x8000;++i)if(actual.registers[i]!=expected.state.registers[i]) {
                if(count++<24)std::fprintf(stderr,"aica[%04x]=%02x expected=%02x\n",i,actual.registers[i],expected.state.registers[i]);
            }
            std::fprintf(stderr,"ORIGINAL_REGISTERS_MISMATCH bytes=%u\n",count);
        }
        if(actual.timer_left!=expected.state.timer_left||actual.timer_step!=expected.state.timer_step) {
            ok=false;std::fprintf(stderr,"ORIGINAL_TIMERS_MISMATCH\n");
        }
        if(actual.mixer!=expected.state.mixer) {
            ok=false;std::fprintf(stderr,"ORIGINAL_MIXER_MISMATCH\n");
            for(unsigned i=0;i<64;++i)if(actual.mixer.channels[i]!=expected.state.mixer.channels[i])
                std::fprintf(stderr,"channel[%u] differs\n",i);
        }
        if(std::memcmp(run.sys.memory.aram(),expected.aram.data(),expected.aram.size())) {
            ok=false;std::fprintf(stderr,"ORIGINAL_ARAM_MISMATCH\n");
        }
        std::string pcm=argv[5];pcm=pcm.substr(0,pcm.rfind('.'))+".stereo";
        std::ifstream audio(pcm,std::ios::binary|std::ios::ate);
        if(!audio||audio.tellg()!=stereo.size()*2)throw std::runtime_error("missing original stereo reference");
        std::vector<std::int16_t> referenceStereo(stereo.size());audio.seekg(0);
        audio.read(reinterpret_cast<char*>(referenceStereo.data()),referenceStereo.size()*2);
        if(!audio||stereo!=referenceStereo) {ok=false;std::fprintf(stderr,"ORIGINAL_STEREO_MISMATCH\n");}
        if(!ok)throw std::runtime_error("independent original sound-reference mismatch");
        std::puts("ORIGINAL_AICA_MATCH CPU+timers+registers+64_channels+DSP+8MiB_ARAM+stereo");
    }
#ifdef ALPHA_ARM_AOT
    // Prove a mutation cannot silently execute the previously compiled opcode.
    const auto pc=run.aica.arm.next_pc();
    auto* code=run.sys.memory.aram()+pc;
    *code^=0xff;
    bool rejected=false;
    try { run.aica.arm.run(1024); }
    catch(const std::runtime_error& e) { rejected=std::string(e.what())=="native ARM code differs from verified image"; }
    if(!rejected)throw std::runtime_error("modified ARM code was not rejected");
    run.aica.arm.set_reg(dream::aica::R15_ARM_NEXT,0x7ffffc);
    rejected=false;
    try { run.aica.arm.run(1024); }
    catch(const std::runtime_error& e) { rejected=std::string(e.what())=="missing compiled ARM target"; }
    if(!rejected)throw std::runtime_error("uncompiled ARM target was not rejected");
#ifdef DREAM_ARM7_NATIVE_ONLY
    Rig noExecutor(argv[1]);noExecutor.release();rejected=false;
    try { noExecutor.aica.arm.run(1024); }
    catch(const std::runtime_error& e) { rejected=std::string(e.what())=="native ARM executor is missing"; }
    if(!rejected)throw std::runtime_error("native-only core allowed a missing executor");
#endif
#endif
    std::printf("ARM_OK samples=%u instructions=%llu compiled=%llu interpreted=%llu fiqs=%llu swis=%llu undefined=%llu unique=%zu nonzero_samples=%llu\n",
        completed,(unsigned long long)instructions,(unsigned long long)compiled,
        (unsigned long long)interpreted,(unsigned long long)run.aica.arm.fiqs,
        (unsigned long long)run.aica.arm.swis,(unsigned long long)run.aica.arm.undefined_ops,trace.size(),
        (unsigned long long)run.aica.mixer.nonzero_samples);
    return 0;
}
int main(int argc,char** argv) {
    try { return check_driver(argc,argv); }
    catch(const std::exception& e) { std::fprintf(stderr,"ARM_CHECK_FAILED %s\n",e.what());return 1; }
}
