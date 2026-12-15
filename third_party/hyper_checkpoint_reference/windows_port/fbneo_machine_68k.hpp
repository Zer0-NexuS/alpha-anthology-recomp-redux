#pragma once
// Native board using FBNeo's 68000 core. All game/shared code runs from
// compiled native banks; platform requests yield to explicit host services.
#include "m68k/m68k.h"
#include "board_config_hyper.hpp"
#include <algorithm>
#include <set>
#include <functional>
#include <sstream>
#ifdef UPPER_FBNEO_DRIVER
#include "m68000_intf.h"
extern void SekSetUpperCodeBank(UINT8*,UINT32);
static UINT8 __fastcall native_read8(UINT32);static UINT16 __fastcall native_read16(UINT32);static UINT32 __fastcall native_read32(UINT32);
static void __fastcall native_write8(UINT32,UINT8);static void __fastcall native_write16(UINT32,UINT16);static void __fastcall native_write32(UINT32,UINT32);
#endif
class Native68kBoard;
static Native68kBoard* native_board=nullptr;
class Native68kBoard {
 std::vector<uint8_t> root,state,stack;
 std::vector<std::vector<uint8_t>> banks;
 std::vector<uint32_t> dispatch; // packed bank (8 bits) and native address (24 bits)
 std::set<uint32_t> syscalls;
 unsigned selected=0,mapped_size=0;uint32_t address=0;Memory* memory=nullptr;bool finished=false;
 uint64_t executed=0;
 bool profiling=std::getenv("UPPER_CPU_PROFILE");std::vector<uint64_t> hits;uint64_t runs=0,bank_changes=0;
 #ifdef UPPER_FBNEO_DRIVER
 static constexpr unsigned byte_xor=1;
 static void end_slice(){SekRunEnd();}
 static unsigned machine_pc(){return SekGetPC(-1);}
 #else
 static constexpr unsigned byte_xor=0;
 static void end_slice(){m68k_end_timeslice();}
 static unsigned machine_pc(){return m68k_get_reg(nullptr,M68K_REG_PC);}
 #endif
 static std::vector<uint8_t> file(const std::string& name){std::ifstream f(name,std::ios::binary|std::ios::ate);if(!f)throw std::runtime_error("native_bank_missing "+name);auto size=f.tellg();f.seekg(0);std::vector<uint8_t> b(size);f.read(reinterpret_cast<char*>(b.data()),size);if(!f)throw std::runtime_error("native_bank_short");return b;}
 uint8_t& byte(uint32_t a){
  if(a<root.size())return root[a^byte_xor];
  if(a>=0x100000&&a<0x200000){auto& b=banks[selected];if(a-0x100000<b.size())return b[(a-0x100000)^byte_xor];}
  if(a>=0x600000&&a<0x620000)return state[(a-0x600000)^byte_xor];
  if(a>=0xe00000&&a<0xe20000)return stack[(a-0xe00000)^byte_xor];
  std::fprintf(stderr,"NATIVE_UNMAPPED %x M68KPC=%x source=%x bank=%u bytes=%zu\n",a,machine_pc(),s32(672),selected,banks[selected].size());throw std::runtime_error("native_unmapped");
 }
 uint32_t s32(unsigned a){
#ifdef UPPER_FBNEO_DRIVER
  uint32_t v;std::memcpy(&v,state.data()+a,4);return (v<<16)|(v>>16);
#else
  return (state[a]<<24)|(state[a+1]<<16)|(state[a+2]<<8)|state[a+3];
#endif
 }
 void s32(unsigned a,uint32_t v){
#ifdef UPPER_FBNEO_DRIVER
  v=(v<<16)|(v>>16);std::memcpy(state.data()+a,&v,4);
#else
  state[a]=v>>24;state[a+1]=v>>16;state[a+2]=v>>8;state[a+3]=v;
#endif
 }
 uint64_t s64(unsigned a){return (uint64_t(s32(a))<<32)|s32(a+4);}
 void s64(unsigned a,uint64_t v){s32(a,v>>32);s32(a+4,v);}
 void import_state(){auto* c=memory->cpu;for(unsigned i=0;i<32;++i)for(unsigned j=0;j<2;++j)s64(i*16+j*8,c->r[i].u64[j]);for(unsigned j=0;j<2;++j){s64(512+j*8,c->hi.u64[j]);s64(528+j*8,c->lo.u64[j]);}for(unsigned i=0;i<32;++i)s32(544+i*4,c->f[i].u32);
  s32(672,c->pc);s32(676,c->next_pc);s32(680,c->prev_pc);s32(684,c->opcode);s32(688,c->branch);s32(692,c->branch_taken);s32(696,c->delay_slot);s64(700,c->count);s64(708,c->total_cycles);
  for(unsigned i=0;i<4096;++i){uint32_t v;std::memcpy(&v,c->spr->buf+i*4,4);s32(716+i*4,v);}
  s32(17100,c->status);s32(17104,c->cause);s32(17108,c->exception);s32(17112,c->fcr);s32(17116,c->a.u32);s64(17120,c->sa);s32(17128,c->wired);s32(17132,c->taglo);s32(17136,c->epc);s32(17140,c->errorepc);
  for(unsigned which=0;which<2;++which){auto* v=which?c->vu1:c->vu0;unsigned base=17144+which*16992;for(unsigned i=0;i<32;++i)for(unsigned j=0;j<2;++j)s64(base+i*16+j*8,v->vf[i].u64[j]);for(unsigned i=0;i<16;i+=2)s32(base+512+i*2,(uint32_t(v->vi[i])<<16)|v->vi[i+1]);for(unsigned i=0;i<16;++i)s32(base+544+i*4,v->cr[i]);for(unsigned i=0;i<1024;++i)for(unsigned j=0;j<2;++j)s64(base+608+i*16+j*8,v->vu_mem[i].u64[j]);}
 }
 void export_state(){auto* c=memory->cpu;for(unsigned i=0;i<32;++i)for(unsigned j=0;j<2;++j)c->r[i].u64[j]=s64(i*16+j*8);for(unsigned j=0;j<2;++j){c->hi.u64[j]=s64(512+j*8);c->lo.u64[j]=s64(528+j*8);}for(unsigned i=0;i<32;++i)c->f[i].u32=s32(544+i*4);
  c->pc=s32(672);c->next_pc=s32(676);c->prev_pc=s32(680);c->opcode=s32(684);c->branch=s32(688);c->branch_taken=s32(692);c->delay_slot=s32(696);c->count=s64(700);c->total_cycles=s64(708);
  for(unsigned i=0;i<4096;++i){uint32_t v=s32(716+i*4);std::memcpy(c->spr->buf+i*4,&v,4);}
  c->status=s32(17100);c->cause=s32(17104);c->exception=s32(17108);c->fcr=s32(17112);c->a.u32=s32(17116);c->sa=s64(17120);c->wired=s32(17128);c->taglo=s32(17132);c->epc=s32(17136);c->errorepc=s32(17140);
  for(unsigned which=0;which<2;++which){auto* v=which?c->vu1:c->vu0;unsigned base=17144+which*16992;for(unsigned i=0;i<32;++i)for(unsigned j=0;j<2;++j)v->vf[i].u64[j]=s64(base+i*16+j*8);for(unsigned i=0;i<16;i+=2){auto word=s32(base+512+i*2);v->vi[i]=word>>16;v->vi[i+1]=word;}for(unsigned i=0;i<16;++i)v->cr[i]=s32(base+544+i*4);for(unsigned i=0;i<1024;++i)for(unsigned j=0;j<2;++j)v->vu_mem[i].u64[j]=s64(base+608+i*16+j*8);}
 }
 // Include four bytes for the 68000 instruction prefetch at a bank-end RTS.
 // Clear the old tail so switching to a shorter bank cannot expose stale data.
 void map_bank(){
#ifdef UPPER_FBNEO_DRIVER
  SekSetUpperCodeBank(banks[selected].data(),banks[selected].size());
#endif
 }
public:
 size_t bank_storage_bytes()const{size_t n=0;for(auto& b:banks)n+=b.size();return n;}
 using Loader=std::function<std::vector<uint8_t>(const std::string&)>;
 explicit Native68kBoard(const std::string& dir):Native68kBoard([dir](const std::string& name){return file(dir+"/"+name);}){}
 explicit Native68kBoard(Loader load):state(0x20000),stack(0x20000),dispatch((0x5af140-0x100000)/4){
  root=load("root.bin");root.resize(0x10000);auto names=load("bank_files.txt");std::istringstream list(std::string(names.begin(),names.end()));std::string name;while(std::getline(list,name)){banks.push_back(load(name));banks.back().resize((banks.back().size()+4+0x3ff)&~size_t(0x3ff));}if(banks.size()!=UPPER_NATIVE_BANKS)throw std::runtime_error("native_bank_count");
  auto bytes=load("dispatch.bin");auto le=[&](unsigned a){return uint32_t(bytes[a])|(uint32_t(bytes[a+1])<<8)|(uint32_t(bytes[a+2])<<16)|(uint32_t(bytes[a+3])<<24);};
  if(bytes.size()!=4+size_t(le(0))*12)throw std::runtime_error("dispatch_length");for(unsigned at=4;at<bytes.size();at+=12)dispatch[(le(at)-0x100000)/4]=(le(at+4)<<24)|le(at+8);
  bytes=load("services.bin");for(unsigned at=0;at<bytes.size();at+=4)syscalls.insert(le(at));
  for(auto pc:syscalls)if(pc>=0x100000&&pc<0x5af140)dispatch[(pc-0x100000)/4]=UPPER_NATIVE_YIELD;
  for(unsigned pc:{0x147c90,0x147e10,0x155080,0x154b00,0x154c10,0x154d20,0x154c90,0x150340,0x1507b0,0x14aee0,0x14a450})dispatch[(pc-0x100000)/4]=UPPER_NATIVE_YIELD;
  if(profiling)hits.resize(dispatch.size());native_board=this;
#ifdef UPPER_FBNEO_DRIVER
  auto swap=[](std::vector<uint8_t>& v){for(size_t i=0;i<v.size();i+=2)std::swap(v[i],v[i+1]);};swap(root);for(auto& b:banks)swap(b);
  SekInit(0,0x68000);SekOpen(0);
  SekSetReadByteHandler(0,native_read8);SekSetReadWordHandler(0,native_read16);SekSetReadLongHandler(0,native_read32);SekSetWriteByteHandler(0,native_write8);SekSetWriteWordHandler(0,native_write16);SekSetWriteLongHandler(0,native_write32);
  SekMapMemory(root.data(),0,0xffff,MAP_ROM);map_bank();SekMapMemory(state.data(),0x600000,0x61ffff,MAP_RAM);SekMapMemory(stack.data(),0xe00000,0xe1ffff,MAP_RAM);SekReset();SekClose();
#else
  m68k_init();m68k_set_cpu_type(M68K_CPU_TYPE_68000);m68k_pulse_reset();
#endif
 }
 ~Native68kBoard(){
 if(profiling){std::vector<std::pair<uint64_t,unsigned>> hot;for(unsigned i=0;i<hits.size();++i)if(hits[i])hot.push_back({hits[i],0x100000+i*4});std::sort(hot.rbegin(),hot.rend());std::fprintf(stderr,"PROFILE runs=%llu bank_changes=%llu\n",(unsigned long long)runs,(unsigned long long)bank_changes);for(unsigned i=0;i<std::min<size_t>(hot.size(),70);++i)std::fprintf(stderr,"HOT %08x %llu\n",hot[i].second,(unsigned long long)hot[i].first);}

#ifdef UPPER_FBNEO_DRIVER
  SekSetUpperCodeBank(nullptr,0);SekExit();
#endif
  native_board=nullptr;
 }
 uint32_t read(uint32_t a,unsigned n){
  if(a==0x800004&&n==1)return readmem<uint8_t>(memory,address);
  if(a==0x800006&&n==2)return readmem<uint16_t>(memory,address);
  if(a==0x800008&&n==4)return readmem<uint32_t>(memory,address);
  if(a==0x800010&&n==4){uint32_t pc=s32(672);if(pc<0x100000||pc>=0x5af140){finished=true;end_slice();return UPPER_NATIVE_YIELD;}
   if(profiling)++hits[(pc-0x100000)/4];uint32_t entry=dispatch[(pc-0x100000)/4],entry_pc=entry&0xffffff,bank=entry>>24;if(entry_pc==UPPER_NATIVE_YIELD){finished=true;end_slice();return UPPER_NATIVE_YIELD;}if(!entry_pc||pc%4){std::fprintf(stderr,"NATIVE_MISSING pc=%x\n",pc);throw std::runtime_error("native_missing_block");}
   if(selected!=bank){++bank_changes;selected=bank;
#ifdef UPPER_FBNEO_DRIVER
    map_bank();
#endif
   }return entry_pc;}
  uint32_t v=0;for(unsigned i=0;i<n;++i)v=(v<<8)|byte(a+i);return v;
 }
 void write(uint32_t a,uint32_t v,unsigned n){
  if(a==0x800000&&n==4){address=v;return;}
  if(a==0x800004&&n==1){writemem<uint8_t>(memory,address,v);return;}
  if(a==0x800006&&n==2){writemem<uint16_t>(memory,address,v);return;}
  if(a==0x800008&&n==4){writemem<uint32_t>(memory,address,v);return;}
  if(a==0x800014&&n==4){executed+=v;return;}
  if(a==0x800020&&n==4){std::fprintf(stderr,"NATIVE_TRAP source=%x code=%x\n",s32(672),v);throw std::runtime_error("source_trap");}
  for(unsigned i=0;i<n;++i)byte(a+i)=v>>(8*(n-1-i));
 }
 uint64_t run(Memory& m){++runs;memory=&m;import_state();executed=0;finished=false;unsigned slices=0;
 try{
#ifdef UPPER_FBNEO_DRIVER
  SekOpen(0);while(!finished){SekRun(2000000);if(++slices>1000){SekClose();throw std::runtime_error("native_instruction_budget");}}SekClose();
#else
  while(!finished){m68k_execute(2000000);if(++slices>1000)throw std::runtime_error("native_instruction_budget");}
#endif
 }catch(...){
#ifdef UPPER_FBNEO_DRIVER
  SekClose();
#endif
  std::fprintf(stderr,"NATIVE_FAULT source=%x address=%x\n",s32(672),m.fault);throw;
 }
  export_state();return executed;
 }
 bool is_syscall(uint32_t pc)const{return syscalls.count(pc);}
};
#ifdef UPPER_FBNEO_DRIVER
static UINT8 __fastcall native_read8(UINT32 a){return native_board->read(a,1);}static UINT16 __fastcall native_read16(UINT32 a){return native_board->read(a,2);}static UINT32 __fastcall native_read32(UINT32 a){return native_board->read(a,4);}
static void __fastcall native_write8(UINT32 a,UINT8 v){native_board->write(a,v,1);}static void __fastcall native_write16(UINT32 a,UINT16 v){native_board->write(a,v,2);}static void __fastcall native_write32(UINT32 a,UINT32 v){native_board->write(a,v,4);}
#else
extern "C" {
 unsigned M68KReadByte(unsigned a){return native_board->read(a,1);}unsigned M68KReadWord(unsigned a){return native_board->read(a,2);}unsigned M68KReadLong(unsigned a){return native_board->read(a,4);}
 void M68KWriteByte(unsigned a,unsigned v){native_board->write(a,v,1);}void M68KWriteWord(unsigned a,unsigned v){native_board->write(a,v,2);}void M68KWriteLong(unsigned a,unsigned v){native_board->write(a,v,4);}
 unsigned M68KFetchByte(unsigned a){return M68KReadByte(a);}unsigned M68KFetchWord(unsigned a){return M68KReadWord(a);}unsigned M68KFetchLong(unsigned a){return M68KReadLong(a);}
 unsigned (*M68KReadByteDebug)(unsigned)=M68KReadByte;unsigned (*M68KReadWordDebug)(unsigned)=M68KReadWord;unsigned (*M68KReadLongDebug)(unsigned)=M68KReadLong;
 void (*M68KWriteByteDebug)(unsigned,unsigned)=M68KWriteByte;void (*M68KWriteWordDebug)(unsigned,unsigned)=M68KWriteWord;void (*M68KWriteLongDebug)(unsigned,unsigned)=M68KWriteLong;
 void M68KResetCallback(){}int M68KIRQAcknowledge(int){return 0;}void M68KRTECallback(){}void M68KcmpildCallback(unsigned,int){}int M68KTASCallback(){return 1;}
}
#endif

#ifndef HYPER_COMBINED_CPU
using NativeBoard=Native68kBoard;
#endif
