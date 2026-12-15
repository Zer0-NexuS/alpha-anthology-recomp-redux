#include "language_resources.h"
#include "../naomi/native_memory.h"
#include "english_resources_data.h"
#include <algorithm>
#include <cstring>
#include <stdexcept>

namespace alpha::dreamcast {
namespace {
thread_local LocalizationState* active=nullptr;
}
LocalizationScope::LocalizationScope(GameLanguage language,dream::mem::DcMemory&m):state_{language,&m,{}},previous_(active){active=&state_;}
LocalizationScope::~LocalizationScope(){active=previous_;}
void bind_english_ending_text(const std::uint8_t* data,std::size_t bytes){
 if(active){active->ending=data;active->ending_bytes=bytes;active->probes.clear();}
}
bool english_text(std::uint32_t pointer) noexcept{
 if(!active||active->language!=GameLanguage::English)return false;
 const auto a=pointer&0x1fffffffu;
 auto& m=*active->memory;
 if(a<0x0c000000u||std::uint64_t(a)+32>0x0c000000ull+m.ram_size())return false;
 std::array<std::uint8_t,32> prefix;
 std::memcpy(prefix.data(),m.ram()+a-0x0c000000u,prefix.size());
 for(const auto& p:active->probes)if(p.pointer==a&&p.prefix==prefix)return p.english;
 // Zero padding is not a text identity. Original Japanese local-glyph words
 // also cannot form the consecutive ASCII bytes in a verified donor prefix.
 bool result=false;unsigned consecutive=0,longest=0;
 for(auto v:prefix){consecutive=(v>=32&&v<=126)?consecutive+1:0;longest=std::max(longest,consecutive);}
 if(longest>=4)for(const auto& p:english_resources::patches){
  if(p.text_bytes<32)continue;
  const auto first=p.after+p.text_offset,last=first+p.text_bytes;
  if(std::search(first,last,prefix.begin(),prefix.end())!=last){result=true;break;}
 }
 // Ending text is embedded in its verified native module, then passed through
 // the same original text-object dispatcher as opening stories and win quotes.
 if(!result&&longest>=4&&active->ending&&active->ending_bytes>=prefix.size()){
  const auto first=active->ending,last=first+active->ending_bytes;
  result=std::search(first,last,prefix.begin(),prefix.end())!=last;
 }
 if(active->probes.size()>=128)active->probes.erase(active->probes.begin());
 active->probes.push_back({a,prefix,result});return result;
}
std::uint32_t english_victory_offset(std::uint32_t original_table,std::uint32_t twice_quote_index){
 if(!active||active->language!=GameLanguage::English||(twice_quote_index&1u)||twice_quote_index>14)
  throw std::runtime_error("Invalid Dreamcast English victory quote selection");
 for(const auto& table:english_resources::victory_tables)
  if((table.original_table&0x1fffffffu)==(original_table&0x1fffffffu))
   return table.offsets[twice_quote_index/2]&~1u;
 throw std::runtime_error("Unknown Dreamcast English victory quote table");
}
void localize_resource_read(std::uint32_t lba,std::uint32_t sectors,
                            std::uint32_t destination,dream::mem::DcMemory&m){
 if(!active||active->language!=GameLanguage::English)return;
 const auto count=std::uint64_t(sectors)*2048,begin=std::uint64_t(lba)*2048,end=begin+count;
 const auto ram=destination&0x1fffffffu;
 const bool inRam=ram>=0x0c000000u&&std::uint64_t(ram)+count<=0x0c000000ull+m.ram_size();
 for(const auto& p:english_resources::patches){
  const auto first=std::max(begin,p.disk),last=std::min(end,p.disk+p.bytes);
  if(first>=last)continue;
  if(!inRam)throw std::runtime_error("English resource destination exceeds game RAM");
  const auto source=std::size_t(first-p.disk),n=std::size_t(last-first);
  const auto address=ram+std::uint32_t(first-begin);
  if(std::memcmp(m.ram()+address-0x0c000000u,p.before+source,n))
   throw std::runtime_error("Dreamcast English resource source differs from Matching Service");
  for(std::size_t i=0;i<n;++i)
   if(p.before[source+i]!=p.after[source+i])alpha::naomi::memory::write8(m,address+std::uint32_t(i),p.after[source+i]);
 }
}
}
