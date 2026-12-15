#include "vmu_policy.h"
namespace alpha::naomi {
thread_local SelectorCountryTrace selector_country_trace=nullptr;
unsigned vmu_selector_country(unsigned country,std::uint32_t source_pc) noexcept {
 const unsigned portable=0;
 if(selector_country_trace)selector_country_trace(source_pc,country,portable);
 return portable;
}
}
