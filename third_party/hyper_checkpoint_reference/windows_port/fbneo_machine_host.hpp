#pragma once
// Windows acceleration of the same generated Hyper blocks. ProgramState is
// the original ee_state shared by the generated host objects, never the
// compact, byte-swapped state used inside the separate 68000 implementation.
#include <set>
#include "fast_dispatch.hpp"

class NativeHostBoard {
 using Block=unsigned (*)(Memory&);
 static constexpr uint32_t base=0x100000,limit=0x5af140;
 std::vector<Block> dispatch;
 std::set<uint32_t> syscalls;
 static bool platform_yield(uint32_t pc) {
  switch(pc){
   case 0x147c90:case 0x147e10:case 0x155080:
   case 0x154b00:case 0x154c10:case 0x154d20:case 0x154c90:
   case 0x150340:case 0x1507b0:case 0x14aee0:case 0x14a450:return true;
   default:return false;
  }
 }
public:
 using Loader=std::function<std::vector<uint8_t>(const std::string&)>;
 explicit NativeHostBoard(Loader load):dispatch((limit-base)/4,nullptr){
  auto bytes=load("services.bin");if(bytes.size()%4)throw std::runtime_error("services_size");
  for(unsigned at=0;at<bytes.size();at+=4)
   syscalls.insert(uint32_t(bytes[at])|(uint32_t(bytes[at+1])<<8)|(uint32_t(bytes[at+2])<<16)|(uint32_t(bytes[at+3])<<24));
  for(unsigned i=0;i<upper_fast_block_count;++i){auto& b=upper_fast_blocks[i];
   if(b.pc<base||b.pc>=limit||(b.pc&3))throw std::runtime_error("host_block_range");
   if(!is_syscall(b.pc)&&!platform_yield(b.pc))dispatch[(b.pc-base)/4]=b.run;
  }
 }
 size_t bank_storage_bytes()const{return dispatch.size()*sizeof(Block);}
 bool is_syscall(uint32_t pc)const{return syscalls.count(pc)!=0;}
 uint64_t run(Memory& m){
  uint64_t n=0;
  while(n<8000000){
   uint32_t pc=m.cpu->pc;
   if(pc<base||pc>=limit)return n;
   auto block=(pc&3)?nullptr:dispatch[(pc-base)/4];
   if(!block){
    if(is_syscall(pc)||platform_yield(pc))return n;
    char msg[96];std::snprintf(msg,sizeof(msg),"host_block_missing pc=%x next=%x",pc,m.cpu->next_pc);throw std::runtime_error(msg);
   }
   unsigned done=block(m);
   if(!done)throw std::runtime_error("host_block_no_progress");
   n+=done;
  }
  throw std::runtime_error("host_call_budget");
 }
};
