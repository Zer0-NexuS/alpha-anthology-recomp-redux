#include "../src/dreamcast/language_resources.h"
#include "../src/naomi/native_memory.h"
#include "english_resources_data.h"
#include <algorithm>
#include <cassert>
#include <cstring>
#include <iostream>

int main(){
 using namespace alpha;using namespace alpha::dreamcast;
 dream::mem::DcMemory memory;alpha::naomi::memory::Scope binding(memory);
 constexpr std::uint32_t staging=0x0c300000,relocated=0x0c600000;
 unsigned slots=0,stories=0,winners=0;
 {
  LocalizationScope english(GameLanguage::English,memory);
  for(const auto& p:english_resources::patches){
   if(!p.text_bytes)continue; // This acceptance test covers the 73 text slots.
   assert(p.bytes<=4096&&p.disk%2048==0);
   auto* buffer=memory.ram()+staging-0x0c000000;
   std::memset(buffer,0x5a,4096);std::memcpy(buffer,p.before,p.bytes);
   localize_resource_read(std::uint32_t(p.disk/2048),1,staging,memory);
   localize_resource_read(std::uint32_t(p.disk/2048)+1,1,staging+2048,memory);
   assert(std::memcmp(buffer,p.after,p.bytes)==0);
   assert(std::all_of(buffer+p.bytes,buffer+4096,[](auto b){return b==0x5a;}));
   auto* copied=memory.ram()+relocated-0x0c000000;std::memcpy(copied,buffer,p.bytes);
   assert(english_text(relocated+p.text_offset));
   if(p.text_offset==0x934){++stories;for(unsigned page=0;page<4;++page)if(p.after[p.text_offset+page*74])assert(english_text(relocated+p.text_offset+page*74));}else ++winners;
   assert(english_text((relocated|0x80000000u)+p.text_offset));
   std::memcpy(copied,p.before,p.bytes);assert(!english_text(relocated+p.text_offset));
   std::memcpy(copied,p.after,p.bytes);assert(english_text(relocated+p.text_offset));
   {LocalizationScope japanese(GameLanguage::Japanese,memory);assert(!english_text(relocated+p.text_offset));}
   assert(english_text(relocated+p.text_offset));
   std::memcpy(buffer,p.before,p.bytes);buffer[p.bytes-1]^=1;bool rejected=false;
   const auto damagedSector=(p.bytes-1)/2048;try{localize_resource_read(std::uint32_t(p.disk/2048)+damagedSector,1,staging+damagedSector*2048,memory);}catch(const std::runtime_error&){rejected=true;}
   assert(rejected);++slots;
  }
  for(bool original:{false,true}){
   set_original_dialogue(original);
   for(const auto& table:english_resources::victory_tables)for(unsigned index=0;index<8;++index){
    auto exact=table.offsets[index];
    assert(english_victory_offset(table.original_table,index*2)==
      ((original&&table.original_table==0x8c10aff0u)?exact:(exact&~1u)));
   }
  }
  bool invalid=false;try{english_victory_offset(english_resources::victory_tables[0].original_table,16);}catch(const std::runtime_error&){invalid=true;}assert(invalid);
  assert(!english_text(0x0c000000));assert(!english_text(0xa0001000));
 }
 assert(!english_text(relocated+0x934));
 {
  LocalizationScope japanese(GameLanguage::Japanese,memory);const auto& p=english_resources::patches[0];
  auto* b=memory.ram()+staging-0x0c000000;std::memcpy(b,p.before,p.bytes);
  localize_resource_read(std::uint32_t(p.disk/2048),2,staging,memory);assert(std::memcmp(b,p.before,p.bytes)==0);
 }
 assert(slots==73&&stories==36&&winners==37);std::cout<<"PASS story_slots="<<stories<<" victory_slots="<<winners<<" split_reads=true relocated_text=true reused_buffers=true language_isolation=true modified_source_rejected=true\n";
}
