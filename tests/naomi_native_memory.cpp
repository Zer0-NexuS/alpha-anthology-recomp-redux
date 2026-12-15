#include "native_memory.h"
#include <array>
#include <iostream>
#include <stdexcept>
namespace fast=alpha::naomi::memory;
static unsigned checks=0;
static void check(bool b){++checks;if(!b)throw std::runtime_error("Native RAM adapter comparison failed at "+std::to_string(checks));}
struct Device: dream::mem::MmioHandler {
 unsigned reads=0,writes=0;std::uint32_t value=0;
 std::uint32_t read(std::uint32_t,unsigned)override{++reads;return value;}
 void write(std::uint32_t,std::uint32_t v,unsigned)override{++writes;value=v;}
};
template<class T> void compare(dream::mem::DcMemory& m,std::uint32_t a,T value){
 fast::store<T>(m,a,value);T expected{};
 if constexpr(sizeof(T)==1)expected=m.read8(a);
 else if constexpr(sizeof(T)==2)expected=m.read16(a);
 else if constexpr(sizeof(T)==4)expected=m.read32(a);
 else expected=m.read64(a);
 check(expected==value);check(fast::load<T>(m,a)==expected);
}
int main()try{
 using M=dream::mem::DcMemory;
 for(auto hardware:{M::Hardware::Dreamcast,M::Hardware::Naomi}){
  M m(hardware),other(hardware);check(!fast::plain_ram(m,0x0c000000,4));
  {fast::Scope binding(m);
   for(auto segment:{0u,0x20000000u,0x40000000u,0x60000000u,0x80000000u,0xa0000000u,0xc0000000u})
    for(auto mirror:{0x0c000000u,0x0d000000u,0x0e000000u,0x0f000000u})
     for(unsigned off=0;off<17;++off){auto a=segment|mirror|off;check(fast::plain_ram(m,a,8));
      compare<std::uint8_t>(m,a,0xb7);compare<std::uint16_t>(m,a,0xabcd);
      compare<std::uint32_t>(m,a,0x89abcdef);compare<std::uint64_t>(m,a,0xfedcba9876543210ull);
     }
   check(!fast::plain_ram(other,0x0c000000,4));compare<std::uint32_t>(other,0x0c000004,0x12345678);
   {fast::Scope nested(other);check(fast::plain_ram(other,0x0c000000,4));check(!fast::plain_ram(m,0x0c000000,4));}
   check(fast::plain_ram(m,0x0c000000,4));
   const auto end=0x0c000000u+m.ram_size();check(fast::plain_ram(m,end-8,8));check(!fast::plain_ram(m,end-7,8));
   for(auto a:{0xec000000u,0xfc000000u,0xe0000000u,0x04000000u,0x05000000u,0x00800000u,0x7c000000u,0xff000000u,0x005f0000u})check(!fast::plain_ram(m,a,4));
   compare<std::uint32_t>(m,0x04000000,0x1234abcd);compare<std::uint32_t>(m,0x05000004,0x99887766);
   compare<std::uint32_t>(m,0x00800000,0x55667788);compare<std::uint32_t>(m,0x7c000000,0x55443322);
   compare<std::uint32_t>(m,0xe0000004,0x3456789a);m.intevt=0x320;check(fast::read32(m,0xff000028)==0x320);
   Device device;m.map_mmio(0x005f0000,0x005f0100,&device);unsigned sync=0;m.on_device_access=[&]{++sync;};
   fast::write32(m,0x005f0004,0x11112222);check(fast::read32(m,0x005f0004)==0x11112222);check(device.reads==1&&device.writes==1&&sync==2);
   m.hash_writes=true;unsigned watched=0;m.watch_lo=0x0c000000;m.watch_hi=0x0c000100;m.on_watch_write=[&](auto,auto,auto){++watched;};
   fast::write32(m,0x8c000008,0x12345678);check(m.writes_hashed==1&&watched==1);const auto hash=m.write_hash;
   m.write_hash=0;m.writes_hashed=0;m.write32(0x8c000008,0x12345678);check(m.write_hash==hash&&watched==2);
   m.hash_writes=false;m.on_watch_write={};m.journaling=true;const auto old=m.read64(0x0c000010);
   fast::write64(m,0x0c000010,0x1234567890abcdefull);check(m.journal.size()==2);m.undo_journal();check(m.read64(0x0c000010)==old);
  }check(!fast::active.owner);
 }
 std::cout<<"{\"checks\":"<<checks<<",\"passed\":true}\n";
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}
