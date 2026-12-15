#pragma once
// Experimental direct host execution for equivalence and timing measurement.
#include <set>
#include <sstream>
#include "fast_dispatch.hpp"

class NativeBoard {
 std::set<uint32_t> syscalls;
 static bool platform_yield(uint32_t pc) {
  switch(pc){
   case 0x147c90: case 0x147e10: case 0x155080:
   case 0x154b00: case 0x154c10: case 0x154d20: case 0x154c90:
   case 0x150340: case 0x1507b0: case 0x14aee0: case 0x14a450:
    return true;
   default:return false;
  }
 }
public:
 using Loader=std::function<std::vector<uint8_t>(const std::string&)>;
 explicit NativeBoard(Loader load){
  auto bytes=load("services.bin");
  if(bytes.size()%4)throw std::runtime_error("services_size");
  for(unsigned at=0;at<bytes.size();at+=4)
   syscalls.insert(uint32_t(bytes[at])|(uint32_t(bytes[at+1])<<8)|(uint32_t(bytes[at+2])<<16)|(uint32_t(bytes[at+3])<<24));
 }
 size_t bank_storage_bytes()const{return 0;}
 bool is_syscall(uint32_t pc)const{return syscalls.count(pc)!=0;}
 uint64_t run(Memory& m){
  uint64_t n=0;
  while(n<8000000){
   uint32_t pc=m.cpu->pc;
   if(pc<0x100000||pc>=0x5af140||is_syscall(pc)||platform_yield(pc))return n;
   struct Cached{uint32_t pc=~uint32_t(0);const FastBlock* block=nullptr;};
   static Cached cache[4096];auto& slot=cache[(pc>>2)&4095];
   if(slot.pc!=pc){slot.pc=pc;auto* begin=upper_fast_blocks;auto* end=begin+upper_fast_block_count;
    auto* found=std::lower_bound(begin,end,pc,[](const FastBlock& b,uint32_t p){return b.pc<p;});
    slot.block=found!=end&&found->pc==pc?found:nullptr;}
   unsigned done=0;
   try{done=slot.block?slot.block->run(m):0;}
   catch(const std::exception& e){std::fprintf(stderr,"HOST_FAULT pc=%x fault=%x next=%x %s\n",pc,m.fault,m.cpu->next_pc,e.what());throw;}
   if(!done){char msg[160];std::snprintf(msg,sizeof(msg),"host_block_missing pc=%x next=%x branch=%u dirty=%u",pc,m.cpu->next_pc,m.cpu->branch,m.code_dirty[pc>>12]);throw std::runtime_error(msg);}
   n+=done;
  }
  throw std::runtime_error("host_call_budget");
 }
};
