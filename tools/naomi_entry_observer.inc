// Read-only diagnostic hook for pinned Flycast v2.7, included before ReadNexOp.
// No guest memory/code/input changes. Capture immediately before the original
// game entry instruction is fetched, then stop this private reference process.
#include "hw/aica/aica_if.h"
#include "hw/aica/aica_mem.h"
#include "hw/arm7/arm7.h"
#include "hw/arm7/arm_mem.h"
#include "serialize.h"
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <string>
#include <vector>
#include <unordered_set>

void alphaNaomiAudioBegin();
void alphaNaomiAudioEnd(const std::string& path,unsigned expected);

// Optional phase probe: observe the original post-loader BIOS transition without
// stopping, changing guest data, or substituting any firmware routine.
static void alphaNaomiBootObserver(const Sh4Context* ctx)
{
    static const char* output=std::getenv("ALPHA_NAOMI_BOOT_PROBE");
    if(!output)return;
    static bool entered=false;
    const auto physical=ctx->pc&0x1fffffffu;
    if(!entered) {
        if(physical!=0x0c021000u||mem_b[0x21000]!=0x08||mem_b[0x21001]!=0xd2)return;
        entered=true;
    }
    // Read-only discovery of computed transfers, including thread entry through
    // RTS/RTE. A call-only trace misses these real entry points. Only RAM-backed
    // original game destinations are recorded; no guest instruction is changed.
    static const char* transfers=std::getenv("ALPHA_NAOMI_TRACE_TRANSFERS");
    if(transfers&&physical>=0x0c000000u&&physical+2<=0x0e000000u) {
        const auto offset=physical-0x0c000000u;
        const unsigned op=mem_b[offset]|(unsigned(mem_b[offset+1])<<8);
        unsigned target=0;
        const char* kind="indirect";
        if(op==0x000b) {target=ctx->pr;kind="return";}
        else if(op==0x002b) {target=ctx->spc;kind="exception_return";}
        else if((op&0xf0ff)==0x402b||(op&0xf0ff)==0x400b) target=ctx->r[(op>>8)&15];
        else if((op&0xf0ff)==0x0023||(op&0xf0ff)==0x0003) target=ctx->pc+4+ctx->r[(op>>8)&15];
        const unsigned destination=target&0x1fffffffu;
        const bool code=(destination>=0x0c018000u&&destination+128<=0x0c01f000u)||
                        (destination>=0x0c021000u&&destination+128<=0x0c421000u)||
                        (destination>=0x0dd80000u&&destination+128<=0x0dd82000u);
        static std::unordered_set<unsigned> captured;
        if(code&&!(target&1)&&captured.insert(destination).second) {
            static std::FILE* log=std::fopen(transfers,"w");
            if(!log)std::_Exit(2);
            std::fprintf(log,"TRACE_TARGET from=%08x target=%08x bytes=",ctx->pc,target);
            for(unsigned j=0;j<128;++j)std::fprintf(log,"%02x",mem_b[destination-0x0c000000u+j]);
            std::fprintf(log," kind=%s\n",kind);std::fflush(log);
        }
    }
    static unsigned seen=0;
    const unsigned addresses[]={0x0c021000,0x0c07df2e,0x0c020000,0x0c0206ae,0x0c021af8,0x0c03d3a0};
    for(unsigned i=0;i<sizeof(addresses)/sizeof(addresses[0]);++i) {
        if(physical!=addresses[i]||(seen&(1u<<i)))continue;
        seen|=1u<<i;
        char name[64];std::snprintf(name,sizeof name,"/phase_%08x",physical);
        const auto path=std::string(output)+name;
        std::ofstream file(path+".code",std::ios::binary);
        file.write(reinterpret_cast<const char*>(&mem_b[physical-0x0c000000]),128);file.flush();
        if(!file)std::_Exit(2);
        std::ofstream info(path+".json");
        info<<"{\"pc\":"<<ctx->pc<<",\"pr\":"<<ctx->pr<<",\"sr\":"<<ctx->sr.getFull()<<",\"r\":[";
        for(unsigned j=0;j<16;++j)info<<(j?",":"")<<ctx->r[j];
        info<<"]}";info.flush();if(!info)std::_Exit(2);
        std::fprintf(stderr,"ALPHA_BOOT_PHASE pc=%08x pr=%08x sp=%08x\n",ctx->pc,ctx->pr,ctx->r[15]);
        std::fflush(stderr);
    }
}

static void alphaNaomiEntryObserver(const Sh4Context* ctx)
{
    alphaNaomiBootObserver(ctx);
    static const char* output=std::getenv("ALPHA_NAOMI_HANDOFF_OUTPUT");
    if (!output || (ctx->pc & 0x1fffffffu)!=0x0c021000u)
        return;
    if (mem_b[0x21000]!=0x08 || mem_b[0x21001]!=0xd2)
        return;
    std::string prefix=std::string(output)+"/entry";
    auto dump=[&](const char* suffix,const void* data,size_t bytes) {
        std::ofstream file(prefix+suffix,std::ios::binary);
        file.write(static_cast<const char*>(data),bytes);file.flush();
        if(!file)std::_Exit(2);
    };
    auto soundState=[&]() {
    Serializer measure;
    aica::serialize(measure);
    std::vector<unsigned char> state(measure.size());
    Serializer serialize(state.data(),state.size());
    aica::serialize(serialize);
    if(serialize.size()!=state.size())std::_Exit(2);
    dump(".aica",state.data(),state.size());
    dump(".aram",&aica::aica_ram[0],ARAM_SIZE);
    dump(".registers",aica::aica_reg,sizeof aica::aica_reg);
    dump(".arm",aica::arm::arm_Reg,sizeof aica::arm::arm_Reg);
    std::ofstream metadata(prefix+".json");
    metadata<<"{\"pc\":"<<ctx->pc<<",\"sh4_context_bytes\":"<<sizeof(*ctx)
        <<",\"ram_bytes\":"<<RAM_SIZE<<",\"aram_bytes\":"<<ARAM_SIZE
        <<",\"aica_serialized_bytes\":"<<state.size()<<",\"arm_pc\":"
        <<aica::arm::arm_Reg[aica::arm::R15_ARM_NEXT].I
        <<",\"arm_enabled\":"<<(aica::arm::Arm7Enabled?"true":"false")
        <<",\"arm_mode\":"<<aica::arm::armMode
        <<",\"arm_cycle_balance\":"<<aica::arm::arm7ClockTicks
        <<",\"arm_backend\":\""<<(FEAT_AREC==DYNAREC_NONE?"interpreter":"jit")<<"\""
        <<",\"sh4_sr\":"<<ctx->sr.getFull()<<",\"sh4_fpscr\":"<<ctx->fpscr.full
        <<",\"sh4_pr\":"<<ctx->pr<<",\"sh4_r\":[";
    for(unsigned i=0;i<16;++i)metadata<<(i?",":"")<<ctx->r[i];
    metadata<<"],\"source\":\"Flycast v2.7 pre-fetch sound-state observer\"}";
    metadata.flush();if(!metadata)std::_Exit(2);
    std::fprintf(stderr,"ALPHA_ENTRY_CAPTURE pc=%08x arm_pc=%08x aram=%u bytes=%zu\n",
        ctx->pc,aica::arm::arm_Reg[aica::arm::R15_ARM_NEXT].I,ARAM_SIZE,state.size());
    };
    soundState();
    dump(".sh4",ctx,sizeof(*ctx));
    dump(".ram",&mem_b[0],RAM_SIZE);
    // Optional isolated audio experiment: the real BIOS ran normally to game
    // entry. Freeze SH4 here and step only the original sound system. This is
    // explicitly not an observation of normal game execution after entry.
    if(const char* value=std::getenv("ALPHA_NAOMI_AUDIO_SAMPLES")) {
        char* end=nullptr;unsigned long count=std::strtoul(value,&end,10);
        if(!end||*end||count<1||count>100000)std::_Exit(2);
        alphaNaomiAudioBegin();
        aica::arm::run(static_cast<unsigned>(count));
        alphaNaomiAudioEnd(std::string(output)+"/isolated.stereo",count);
        prefix=std::string(output)+"/isolated";
        soundState();
    }
    std::fflush(nullptr);
    std::_Exit(0);
}
