// Mednafen SH7095 integration. See third_party/mednafen-1.32.1/COPYING.
// The CPU core is interpreter execution, explicitly selected by the owner.
extern "C" {
#include "saturn.h"
#include "native_boot.h"
#include "viewport.h"
#include "loading.h"
}
#include "mednafen_cpu.h"
#include "loading_policy.inc"
#include "scene_policy.inc"
#include <algorithm>
#include <array>
#include <bitset>
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cstdint>
#include <memory>
#include <new>
#include <stdexcept>
#include <type_traits>
#include <unordered_map>
namespace alpha_mednafen {
using uint8=std::uint8_t;using uint16=std::uint16_t;using uint32=std::uint32_t;using uint64=std::uint64_t;
using int8=std::int8_t;using int16=std::int16_t;using int32=std::int32_t;using int64=std::int64_t;
using sscpu_timestamp_t=int32;
struct StateMem;
#define INLINE inline
#define NO_INLINE __attribute__((noinline))
#define NO_CLONE
#define MDFN_COLD
#define MDFN_HOT
#define MDFN_FASTCALL
#define MDFN_LIKELY(x) __builtin_expect(bool(x),true)
#define MDFN_UNLIKELY(x) __builtin_expect(bool(x),false)
#define SS_DBG(...) ((void)0)
#define SS_DBGTI(...) ((void)0)
template<typename T,bool aligned=false> inline T MDFN_densb(const void *p){T v;std::memcpy(&v,p,sizeof(v));return v;}
template<typename T,bool aligned=false> inline void MDFN_ennsb(void *p,T v){std::memcpy(p,&v,sizeof(v));}
static inline int32 sign_x_to_s32(unsigned bits,uint32 value){return int32(value<<(32-bits))>>(32-bits);}
template<typename T> T ne16_rbo_be(std::uintptr_t base,uint32 address){
 // Only used by Mednafen's optional cache-bypass hack, disabled in this port.
 T v=0;for(unsigned i=0;i<sizeof(T);++i)v=T((v<<8)|*reinterpret_cast<const uint8*>(base+((address+i)^1u)));return v;
}
#include "sh7095_port.h"
struct Event {int32 event_time=0x7fffffff;};
static constexpr int32 SS_EVENT_DISABLED_TS=0x7fffffff;
static constexpr uint32 HORRIBLEHACK_NOSH2DMAPENALTY=1;
static constexpr unsigned SH7095_EXT_MAP_GRAN_BITS=16;
static thread_local SH7095 *CPU;
static thread_local saturn *machine;
static thread_local int32 SH7095_mem_timestamp;
static thread_local uint32 SH7095_BusLock,SH7095_DB;
static thread_local uint32 ss_horrible_hacks;
static thread_local Event events[2];
static std::bitset<2048> FMIsWriteable;
static std::uintptr_t SH7095_FastMap[65536]; // cache bypass and uncached fast frontend disabled
static uint16 fmap_dummy[32768];
static void SS_SetEventNT(Event *event,int32 when){event->event_time=when;}
static void DBG_AddBranchTrace(unsigned,uint32,int,int=-1){}
static void alpha_mednafen_nested_schedule(){} // outer machine scheduler owns both CPUs
struct Context {
 alignas(SH7095) std::array<std::byte,sizeof(SH7095)*2> storage{};
 SH7095 *cpu(){return reinterpret_cast<SH7095*>(storage.data());}
 uint64 epoch=0,instructions[2]{},host_calls[2]{};
 int32 memory_timestamp=0;uint32 data_bus=0;
 Event dma[2];
 bool ready[2]{};
 bool reported_exception[2]{};
 bool host_service=false;
 unsigned host_bus_depth=0;
 uint32 irq_sources=0,irq_mask=0;bool irq_valid=false;
};
static thread_local std::unordered_map<saturn*,std::unique_ptr<Context>> contexts;
static thread_local Context *active_context;
static Context& activate(saturn *s);
static void shadow(unsigned which){
 auto& a=CPU[which];sh2 *c=which?&machine->slave:&machine->master;
 std::memcpy(c->r,a.R,sizeof(c->r));c->pc=a.PC_ID;c->sr=a.SR;c->gbr=a.GBR;c->vbr=a.VBR;
 c->pr=a.PR;c->mach=a.MACH;c->macl=a.MACL;
 c->cycles=active_context->epoch+uint32(a.timestamp);
}
static uint8 vector_fetch(unsigned which){
 if(which)return 0x40;
 int vector=0x40,level=0;int bit=scu_pending(machine,0,&vector,&level);
 if(bit>=0 && bit<16)machine->scu_ipend&=~(1u<<bit);
 return uint8(vector);
}
static uint8 vector_master(){return vector_fetch(0);}static uint8 vector_slave(){return vector_fetch(1);}
template<typename T,bool write,unsigned buswidth>
static void host_bus(uint32 address,uint32& db,bool burst,int32 *dma_time){
 const unsigned which=machine->cur&&machine->cur->is_slave?1:0;
 sh2 *c=which?&machine->slave:&machine->master;
 if(!active_context->host_service){
  // RAM traffic needs the access clock and caller PC, not a second register
  // file. CD/SMPC diagnostic boundaries may inspect all CPU registers.
  const uint32 physical=address&0x07ffffffu;
  if((physical>=0x05800000u&&physical<0x05a00000u)||(physical>=0x00100000u&&physical<0x00180000u))shadow(which);
  else {c->pc=CPU[which].PC_ID;c->pr=CPU[which].PR;c->cycles=active_context->epoch+uint32(CPU[which].timestamp);}
 }
 const unsigned shift=((address&(buswidth-1))^(buswidth-sizeof(T)))*8;
 const uint32 mask=uint32(T(~T(0)));
 const uint64 previous=c->cycles;
 if constexpr(write){
  T value=T(db>>shift);
  if constexpr(sizeof(T)==1)bus_w8(machine,address,value);
  else if constexpr(sizeof(T)==2)bus_w16(machine,address,value);
  else bus_w32(machine,address,value);
 }else{
  T value;
  if constexpr(sizeof(T)==1)value=bus_r8(machine,address);
  else if constexpr(sizeof(T)==2)value=bus_r16(machine,address);
  else value=bus_r32(machine,address);
  db=(db&~(mask<<shift))|(uint32(value)<<shift);
 }
 // Cartridge/device waits originate in the existing bus. SH7095 handles
 // its own SDRAM timing; the 16-bit CS0 bus costs eight additional clocks.
 int32 wait=int32(c->cycles-previous)+(buswidth==2?8:0);
 if(dma_time)*dma_time+=std::max(1,wait);else SH7095_mem_timestamp+=wait;
 (void)burst;
}
template<typename T,bool write>static void BusRW_DB_CS0(uint32 a,uint32& db,bool burst,int32 *dma){host_bus<T,write,2>(a,db,burst,dma);}
template<typename T,bool write>static void BusRW_DB_CS12(uint32 a,uint32& db,bool burst,int32 *dma){host_bus<T,write,4>(a,db,burst,dma);}
template<typename T,bool write>static void BusRW_DB_CS3(uint32 a,uint32& db,bool burst,int32 *dma){host_bus<T,write,4>(a,db,burst,dma);}
#include "sh7095_port.inc"
static Context& activate(saturn *s){
 if(machine==s&&CPU)return *active_context;
 if(machine&&contexts.contains(machine)){auto& old=*contexts.at(machine);old.memory_timestamp=SH7095_mem_timestamp;old.data_bus=SH7095_DB;std::copy(std::begin(events),std::end(events),old.dma);}
 auto& p=contexts[s];if(!p){p=std::make_unique<Context>();machine=s;CPU=p->cpu();active_context=p.get();
  new(&CPU[0]) SH7095("Mednafen SH2-M",0,vector_master);
  new(&CPU[1]) SH7095("Mednafen SH2-S",1,vector_slave);
  for(unsigned i=0;i<2;++i){CPU[i].Init(true,false);CPU[i].SetDebugMode(true);}
 }
 machine=s;CPU=p->cpu();active_context=p.get();SH7095_mem_timestamp=p->memory_timestamp;SH7095_DB=p->data_bus;SH7095_BusLock=0;std::copy(std::begin(p->dma),std::end(p->dma),events);
 return *p;
}
static void prime(unsigned which,uint32 pc){
 auto& a=CPU[which];a.EPending=0;a.PC=pc;a.ResumePoint=nullptr;a.UCRead_IF_Kludge=0;
 a.IBuffer=a.MRFPI[(pc&~2u)>>29](pc&~2u);
 a.Pipe_IF=uint16(a.IBuffer>>((pc&2u)?0:16));a.PC_IF=pc;
 a.PC+=2;a.DoIDIF_INLINE<true,true,false>();a.PC+=2;
}
static void import(sh2 *c,bool refill){
 auto& a=CPU[c->is_slave];std::memcpy(a.R,c->r,sizeof(c->r));a.SR=c->sr;a.GBR=c->gbr;a.VBR=c->vbr;a.PR=c->pr;a.MACH=c->mach;a.MACL=c->macl;
 a.RecalcPendingIntPEX();if(refill)prime(c->is_slave,c->pc);
}
#include "policy_hooks.inc"
__attribute__((always_inline)) static inline unsigned step(sh2 *c){
 // The public run/step entry has already selected this instance. Repeating
 // TLS/context selection and a full register copy per opcode dominated the
 // measured adapter time without advancing any guest state.
 auto& context=*active_context;auto& a=CPU[c->is_slave];machine->cur=c;
 const uint32 pc=c->pc;const uint16 word=uint16(a.Pipe_ID);
 const unsigned dispatched=a.Pipe_ID>>24;
 const bool executes_opcode=dispatched==InstrDecodeTab[word]||dispatched==(InstrDecodeTab[word]|0x80u);
 bool handled=false;
 if(machine->hle_active&&((pc&0x07ffffffu)==0x00200000u||(pc&0x07ff0000u)==ALPHA_SATURN_SYSTEM_BASE)){
  shadow(c->is_slave);
  context.host_service=true;
  handled=((pc&0x07ffffffu)==0x00200000u&&alpha_saturn_skip_movie(c))||((pc&0x07ff0000u)==ALPHA_SATURN_SYSTEM_BASE&&alpha_saturn_system_step(c));
  context.host_service=false;
 }
 if(handled){
  ++context.host_calls[c->is_slave];a.timestamp=std::max(a.timestamp,int32(c->cycles-context.epoch));import(c,true);shadow(c->is_slave);return 1;
 }
 if(c->halted)return 0;
 if(!c->is_slave){
  const uint32 sources=machine->scu_ipend,mask=machine->scu_reg[0xa0/4];
  if(!context.irq_valid||context.irq_sources!=sources||context.irq_mask!=mask){
   int vector=0,level=0;scu_pending(machine,0,&vector,&level);a.SetIRL(unsigned(level));
   context.irq_sources=sources;context.irq_mask=mask;context.irq_valid=true;
  }
 }
 if(machine->pending_ckchg==2&&!c->is_slave){machine->pending_ckchg=0;machine->scu_ipend=0;a.SetNMI(true);a.SetNMI(false);}
 const auto prior_cycles=a.timestamp;
 if(!context.reported_exception[c->is_slave]&&((a.Pipe_ID>>24)==InstrDecodeTab[0xffff]||(a.Pipe_ID>>24)==(InstrDecodeTab[0xffff]|0x80))){
  context.reported_exception[c->is_slave]=true;
  std::fprintf(stderr,"MEDNAFEN_ILLEGAL core=%d pc=%08x word=%04x next_pc=%08x pipe_if=%08x pr=%08x sp=%08x cycles=%llu\n",c->is_slave,pc,word,a.PC,a.Pipe_IF,c->pr,c->r[15],(unsigned long long)c->cycles);
  if(std::getenv("ALPHA_MEDNAFEN_STRICT_TRACE")){c->halted=1;c->fault_pc=pc;c->fault="Illegal instruction in Mednafen integration trace";return 0;}
 }
 const unsigned physical=pc&0x07ffffffu;
 if(executes_opcode&&!c->is_slave&&physical-ALPHA_INTRO_BASE<ALPHA_INTRO_BYTES)alpha_saturn_loading_scene_pc(c,pc);
 if(executes_opcode&&!c->is_slave&&((physical==ALPHA_LOAD_SCREEN_ENTRY&&word==0x644c)||(physical==ALPHA_LOAD_SCREEN_RETURN&&word==0x000b))){shadow(c->is_slave);alpha_saturn_loading_screen(c,pc,word);}
 machine->cpu_bus_active=1;
 if(c->is_slave)a.Step<1,true,true>();else a.Step<0,true,true>();
 machine->cpu_bus_active=0;
 ++context.instructions[c->is_slave];c->pc=a.PC_ID;c->cycles=context.epoch+uint32(a.timestamp);
 if(executes_opcode&&alpha_mednafen_policy_after(c,pc,word))import(c,false);
 for(unsigned i=0;i<2;++i)if(context.ready[i]&&events[i].event_time<=SH7095_mem_timestamp){
  sh2 *previous=machine->cur;machine->cur=i?&machine->slave:&machine->master;
  events[i].event_time=CPU[i].DMA_Update(SH7095_mem_timestamp);machine->cur=previous;
 }
 if(a.timestamp<=prior_cycles){c->halted=1;c->fault_pc=pc;c->fault="Mednafen CPU made no clock progress";return 0;}
 return 1;
}
} // namespace alpha_mednafen
extern "C" {
uint64_t alpha_sh2_compiled_instructions=0; // legacy ABI; Mednafen instructions are not compiled
uint64_t alpha_sh2_folded_idle_instructions=0;
int alpha_sh2_idle_folding=0;
void sh2_reset(sh2 *c,saturn *s,int slave,uint32_t pc,uint32_t sp){
 using namespace alpha_mednafen;auto& context=activate(s);std::memset(c,0,sizeof(*c));c->sys=s;c->is_slave=slave;c->pc=pc;c->r[15]=sp;c->sr=0xf0;c->if_tag=1;machine->cur=c;
 alpha_saturn_system_cpu_reset(c);auto& a=CPU[slave];a.Init(true,false);a.SetDebugMode(true);a.Reset(true);a.timestamp=int32(s->clk-context.epoch);a.FRT.lastts=a.timestamp;a.FRT_WDT_Recalc_NET();
 a.SetMD5(slave);a.ICR=1;
 // Native system ABI's startup register values, applied to the actual core.
 a.IPRB=uint16(c->onchip[0x60]<<8|c->onchip[0x61]);a.VCRA=0x6061;a.VCRB=0x6263;a.VCRC=0x6465;a.VCRD=0x6600;
 a.SetCCR(c->onchip[0x92]);context.ready[slave]=true;c->cycles=s->clk;c->run_target=s->clk;import(c,true);shadow(slave);
 if(!slave)context.irq_valid=false;
}
int sh2_step(sh2 *c){using namespace alpha_mednafen;activate(c->sys);machine->cur=c;import(c,c->pc!=CPU[c->is_slave].PC_ID);int result=int(step(c));shadow(c->is_slave);return result;}
uint64_t sh2_run(sh2 *c,uint64_t clocks){
 using namespace alpha_mednafen;auto& context=activate(c->sys);auto& a=CPU[c->is_slave];machine->cur=c;
 import(c,c->pc!=a.PC_ID);c->run_target+=clocks;uint64_t retired=0;
 while(context.epoch+uint32(a.timestamp)<c->run_target&&!c->halted){if(!step(c))break;++retired;}
 shadow(c->is_slave);
 if(a.timestamp>0x10000000){const int32 delta=0x08000000;for(unsigned i=0;i<2;++i){CPU[i].AdjustTS(-delta);if(events[i].event_time!=SS_EVENT_DISABLED_TS)events[i].event_time-=delta;}SH7095_mem_timestamp-=delta;context.epoch+=delta;}
 return retired;
}
void sh2_report_ophist(FILE *f){if(f)std::fprintf(f,"CPU backend: Mednafen 1.32.1 SH7095 interpreter\n");}
void alpha_mednafen_capture(void *opaque){
 using namespace alpha_mednafen;auto *c=static_cast<sh2*>(opaque);activate(c->sys);auto& a=CPU[c->is_slave];a.SetFTI(true);a.SetFTI(false);
}
int alpha_mednafen_host_read(saturn *s,uint32_t address,unsigned size,uint32_t *value){
 using namespace alpha_mednafen;if(machine!=s||!active_context||!active_context->host_service||active_context->host_bus_depth)return 0;
 auto& context=*active_context;auto& a=CPU[s->cur&&s->cur->is_slave?1:0];++context.host_bus_depth;
 if(size==1)*value=a.MRFP8[address>>29](address);else if(size==2)*value=a.MRFP16[address>>29](address);else *value=a.MRFP32[address>>29](address);
 --context.host_bus_depth;return 1;
}
int alpha_mednafen_host_write(saturn *s,uint32_t address,unsigned size,uint32_t value){
 using namespace alpha_mednafen;if(machine!=s||!active_context||!active_context->host_service||active_context->host_bus_depth)return 0;
 auto& context=*active_context;auto& a=CPU[s->cur&&s->cur->is_slave?1:0];++context.host_bus_depth;
 if(size==1)a.MWFP8[address>>29](address,uint8(value));else if(size==2)a.MWFP16[address>>29](address,uint16(value));else a.MWFP32[address>>29](address,value);
 --context.host_bus_depth;return 1;
}
void alpha_mednafen_detach(saturn *s){
 using namespace alpha_mednafen;auto it=contexts.find(s);if(it==contexts.end())return;for(unsigned i=0;i<2;++i)it->second->cpu()[i].~SH7095();contexts.erase(it);if(machine==s){machine=nullptr;CPU=nullptr;active_context=nullptr;}
}
void alpha_mednafen_stats_get(saturn *s,struct alpha_mednafen_stats *out){
 using namespace alpha_mednafen;if(!out)return;std::memset(out,0,sizeof(*out));auto it=contexts.find(s);if(it==contexts.end())return;std::copy(std::begin(it->second->instructions),std::end(it->second->instructions),out->instructions);std::copy(std::begin(it->second->host_calls),std::end(it->second->host_calls),out->host_calls);
}
}
