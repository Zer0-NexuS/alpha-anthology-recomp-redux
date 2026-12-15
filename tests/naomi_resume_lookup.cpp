// The match resumes at8c02af86. A shorter overlapping body did not emit that
// block; the enclosing compiled body did. No new CPU translation is needed.
#include "dream/runtime/sh4/abi.h"
#include "dream/runtime/mem/dc_memory.h"
#include <cassert>
#include <cstdio>
#include <stdexcept>
using namespace dream;
using namespace dream::sh4;
static unsigned broad_calls,narrow_calls;
static void broad(Ctx&c,Memory&){c.r[0]=1;}
static void narrow(Ctx&c,Memory&){c.r[0]=2;}
static bool broad_point(std::uint32_t pc)noexcept{return pc==0x8c500000||pc==0x8c500060;}
static bool narrow_point(std::uint32_t pc)noexcept{return pc==0x8c500020||pc==0x8c500080;}
static void broad_resume(Ctx&c,Memory&,std::uint32_t pc){assert(broad_point(pc));++broad_calls;c.r[0]=60;}
static void narrow_resume(Ctx&c,Memory&,std::uint32_t pc){assert(narrow_point(pc));++narrow_calls;c.r[0]=80;}
int main(){
 mem::DcMemory memory(mem::DcMemory::Hardware::Naomi);Ctx c{};c.r[15]=0x8c3d26d4;c.pr=0x8c02af86;
 const FunctionEntry entries[]{
  {0x8c500000,broad,nullptr,0,0x8c500100,broad_resume,broad_point},
  {0x8c500020,narrow,nullptr,0,0x8c500100,narrow_resume,narrow_point}};
 register_functions(entries,2);
 call_indirect(c,memory,0x8c500060);assert(c.r[0]==60&&broad_calls==1&&!narrow_calls);
 resume_at(c,memory,0x8c500060);assert(c.r[0]==60&&broad_calls==2&&!narrow_calls);
 call_indirect(c,memory,0x8c500080);assert(c.r[0]==80&&narrow_calls==1);
 assert(c.r[15]==0x8c3d26d4&&c.pr==0x8c02af86);
 bool rejected=false;try{call_indirect(c,memory,0x8c500064);}catch(const std::runtime_error&){rejected=true;}
 assert(rejected&&broad_calls==2&&narrow_calls==1);
 assert(find_function(0xac500000,&memory)==broad);
 puts("{\"passed\":true,\"overlapping_body_selected_by_emitted_label\":true,\"unknown_pc_rejected\":true,\"entry_alias_preserved\":true,\"stack_and_return_register_preserved\":true,\"interpreter_fallback\":false}");
}
