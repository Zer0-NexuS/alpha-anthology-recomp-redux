#pragma once
#define HYPER_COMBINED_CPU 1
#include "fbneo_machine_68k.hpp"
#include "fbneo_machine_host.hpp"
#undef HYPER_COMBINED_CPU

class NativeBoard {
 std::unique_ptr<Native68kBoard> m68k;
 std::unique_ptr<NativeHostBoard> host;
public:
 using Loader=Native68kBoard::Loader;
 explicit NativeBoard(Loader load){
  const char* mode=std::getenv("HYPER_CPU");
  if(mode&&(!std::strcmp(mode,"68000")||!std::strcmp(mode,"68k")))m68k=std::make_unique<Native68kBoard>(load);
  else if(!mode||!std::strcmp(mode,"host"))host=std::make_unique<NativeHostBoard>(load);
  else throw std::runtime_error("HYPER_CPU must be host or 68000");
  std::fprintf(stderr,"Hyper CPU: %s\n",m68k?"68000 reference":"cached host blocks");
 }
 size_t bank_storage_bytes()const{return m68k?m68k->bank_storage_bytes():host->bank_storage_bytes();}
 bool is_syscall(uint32_t pc)const{return m68k?m68k->is_syscall(pc):host->is_syscall(pc);}
 uint64_t run(Memory& m){return m68k?m68k->run(m):host->run(m);}
 void new_frame(){
#ifdef UPPER_FBNEO_DRIVER
  if(m68k)SekNewFrame();
#endif
 }
};
