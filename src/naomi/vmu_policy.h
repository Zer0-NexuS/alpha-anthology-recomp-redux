#pragma once
#include <cstdint>
namespace alpha::naomi {
using SelectorCountryTrace=void(*)(std::uint32_t,unsigned,unsigned);
extern thread_local SelectorCountryTrace selector_country_trace;
unsigned vmu_selector_country(unsigned country,std::uint32_t source_pc) noexcept;
}
