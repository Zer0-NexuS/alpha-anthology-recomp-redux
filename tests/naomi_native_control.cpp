#include "dream/runtime/sh4/abi.h"
#include "dream/runtime/sh4/native_control.h"
#include "dream/runtime/mem/dc_memory.h"
#include <array>
#include <algorithm>
#include <iostream>
#include <memory>
#include <stdexcept>
using namespace dream::sh4;
static unsigned depth=0,released=0;struct Resource{std::unique_ptr<int> value=std::make_unique<int>(42);Resource(){++depth;}~Resource(){--depth;++released;}};
static void nested(Ctx& c,dream::Memory&m){Resource held;c.r[1]+=17;nonlocal_return(c,m,0x8c001100);return;}
static void entry(Ctx& c,dream::Memory&m){Resource held;nested(c,m);if(native_control::state.pending)return;c.r[0]=0xbad;}
static void target(Ctx& c,dream::Memory&){c.r[0]+=7;c.pr=0xffffffff;}
static void failure(Ctx&,dream::Memory&){Resource held;throw std::runtime_error("real error");}
int main()try{
 FunctionEntry table[]{{0x8c001100,target,nullptr,0,0x8c001104,nullptr,nullptr}};register_functions(table,1);dream::mem::DcMemory memory;
 std::array<std::uint32_t,16> expected{};unsigned checks=0;
 for(bool native:{false,true}){
  Ctx c{};c.pr=0xffffffff;depth=released=0;{native_control::Scope scope(native);run_guest(c,memory,entry);}
  if(depth||released!=2||c.r[0]!=7||c.r[1]!=17||native_control::state.enabled)throw std::runtime_error("Native transfer failed to preserve guest state or C++ resources");++checks;
  if(native){if(!std::equal(expected.begin(),expected.end(),c.r))throw std::runtime_error("Native/exception control transfers differ");++checks;}else std::copy_n(c.r,16,expected.begin());
  bool propagated=false;try{native_control::Scope scope(native);run_guest(c,memory,failure);}catch(const std::runtime_error&e){propagated=std::string(e.what())=="real error";}
  if(!propagated||depth||native_control::state.enabled)throw std::runtime_error("Genuine failure or resource cleanup was lost");++checks;
 }
 std::cout<<"{\"passed\":true,\"checks\":"<<checks<<",\"native_exception_registers_equal\":true,\"cpp_raii_preserved\":true,\"actual_errors_propagated\":true}\n";
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}
