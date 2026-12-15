#pragma once
#include "dream/runtime/mem/dc_memory.h"
namespace alpha::dreamcast {
void reset_character_modules();
void forget_character_module_slot(unsigned slot);
bool activate_character_module(std::uint32_t target,dream::mem::DcMemory&);
void install_character_module(std::uint32_t lba,std::uint32_t sectors,std::uint32_t destination,dream::mem::DcMemory&);
}
