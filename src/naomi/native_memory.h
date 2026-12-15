#pragma once
#include "dream/runtime/mem/dc_memory.h"
#include <cstring>
#include <type_traits>
namespace alpha::naomi::memory {
struct Binding {dream::Memory* owner=nullptr;dream::mem::DcMemory* board=nullptr;std::uint8_t* ram=nullptr;std::uint32_t mask=0;};
inline thread_local Binding active;
class Scope {
 Binding previous_;
public:
 explicit Scope(dream::mem::DcMemory& board):previous_(active){active={&board,&board,board.ram(),std::uint32_t(board.ram_size()-1)};}
 ~Scope(){active=previous_;}
 Scope(const Scope&)=delete;
};
inline bool plain_ram(dream::Memory& m,std::uint32_t a,unsigned size){
 return active.owner==&m&&active.ram&&(a&0xe0000000u)!=0xe0000000u&&
        (a&0x1c000000u)==0x0c000000u&&(a&active.mask)<=active.mask+1u-size;
}
template<class T> [[gnu::always_inline]] inline T load(dream::Memory& m,std::uint32_t a){
 if(plain_ram(m,a,sizeof(T))){T value;std::memcpy(&value,active.ram+(a&active.mask),sizeof(T));return value;}
 if constexpr(sizeof(T)==1)return m.read8(a);
 else if constexpr(sizeof(T)==2)return m.read16(a);
 else if constexpr(sizeof(T)==4)return m.read32(a);
 else return m.read64(a);
}
template<class T> [[gnu::always_inline]] inline void store(dream::Memory& m,std::uint32_t a,T value){
 if(plain_ram(m,a,sizeof(T))&&!active.board->journaling&&!active.board->tracing_writes()){
  std::memcpy(active.ram+(a&active.mask),&value,sizeof(T));return;
 }
 if constexpr(sizeof(T)==1)m.write8(a,value);
 else if constexpr(sizeof(T)==2)m.write16(a,value);
 else if constexpr(sizeof(T)==4)m.write32(a,value);
 else m.write64(a,value);
}
[[gnu::always_inline]] inline std::uint8_t read8(dream::Memory& m,std::uint32_t a){return load<std::uint8_t>(m,a);}
[[gnu::always_inline]] inline std::uint16_t read16(dream::Memory& m,std::uint32_t a){return load<std::uint16_t>(m,a);}
[[gnu::always_inline]] inline std::uint32_t read32(dream::Memory& m,std::uint32_t a){return load<std::uint32_t>(m,a);}
[[gnu::always_inline]] inline std::uint64_t read64(dream::Memory& m,std::uint32_t a){return load<std::uint64_t>(m,a);}
[[gnu::always_inline]] inline void write8(dream::Memory& m,std::uint32_t a,std::uint8_t v){store(m,a,v);}
[[gnu::always_inline]] inline void write16(dream::Memory& m,std::uint32_t a,std::uint16_t v){store(m,a,v);}
[[gnu::always_inline]] inline void write32(dream::Memory& m,std::uint32_t a,std::uint32_t v){store(m,a,v);}
[[gnu::always_inline]] inline void write64(dream::Memory& m,std::uint32_t a,std::uint64_t v){store(m,a,v);}
}
