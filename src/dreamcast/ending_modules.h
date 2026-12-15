#pragma once
#include "../native_language.h"
#include "dream/runtime/mem/dc_memory.h"
namespace alpha::dreamcast {
void reset_ending_modules();
void cancel_ending_module();
void install_ending_module(std::uint32_t lba,std::uint32_t sectors,std::uint32_t destination,dream::mem::DcMemory&);
bool activate_ending_module(std::uint32_t target,dream::mem::DcMemory&,GameLanguage);
void matching_ending_rewards(dream::Memory&);
}
