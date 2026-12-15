#pragma once
#include "dream/runtime/mem/dc_memory.h"
#include "../naomi/native_memory.h"
#include <array>
#include <cstring>
#include <stdexcept>
namespace alpha::dreamcast {
inline std::uint8_t world_tour_tile_visibility(dream::Memory& memory,std::uint32_t object,std::uint32_t regular){
 // Tile3 now owns the whole picture, border and highlight. Matching's old
 // lower-half object14 must stay hidden on initialization and every update;
 // otherwise its separate shade/border reappears when tile3 loses selection.
 return alpha::naomi::memory::read8(memory,object+92u)==14u?0u:std::uint8_t(regular);
}
inline std::uint16_t world_tour_tile_height(dream::Memory& memory,std::uint32_t object,std::uint32_t regular){
 // Both native selection branches overwrite descriptor height. Preserve their
 // registers, palette offsets and dimensions for every other menu tile.
 return std::uint16_t(regular+(alpha::naomi::memory::read8(memory,object+92u)==3u?64u:0u));
}
inline void fix_world_tour_tile(dream::mem::DcMemory& memory){
 // Matching splits World Tour's 176x64 texture into two 176x32 slices.
 // Its selection pass draws only the first descriptor. The USA release's
 // complete descriptor includes both slices and the full selection bounds.
 constexpr std::array<std::uint16_t,8> original{176,64,1,0,0,128,176,160};
 constexpr std::array<std::uint16_t,8> complete{176,128,1,0,0,128,176,192};
 constexpr std::array<std::uint8_t,15> originalGrid{0,1,6,2,5,3,14,4,10,12,7,8,13,9,11};
 constexpr std::array<std::uint8_t,15> completeGrid{0,1,6,2,5,3,3,4,10,12,7,8,13,9,11};
 auto* descriptor=memory.ram()+0x0f6760;
 auto* grid=memory.ram()+0x0f6df8;
 if(std::memcmp(descriptor,original.data(),sizeof(original)))
  throw std::runtime_error("Matching Service World Tour descriptor differs");
 if(std::memcmp(grid,originalGrid.data(),originalGrid.size()))
  throw std::runtime_error("Matching Service mode navigation grid differs");
 std::memcpy(descriptor,complete.data(),sizeof(complete));
 // The USA menu aliases both World Tour grid cells to the same mode3.
 // Never let the cursor select obsolete half14 or its blank description.
 std::memcpy(grid,completeGrid.data(),completeGrid.size());
}
}
