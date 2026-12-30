#pragma once
#include "../native_language.h"
#include "dream/runtime/mem/dc_memory.h"
#include <array>
#include <vector>

namespace alpha::dreamcast {
// The game copies PAC text out of its disc staging buffer. Recognize exact
// donor text after relocation; do not treat a reused RAM address as English.
struct TextProbe {std::uint32_t pointer;std::array<std::uint8_t,32> prefix;bool english;bool compact=false;};
struct LocalizationState {GameLanguage language;dream::mem::DcMemory* memory;std::vector<TextProbe> probes;const std::uint8_t* ending=nullptr;std::size_t ending_bytes=0;};
class LocalizationScope {
 LocalizationState state_;
 LocalizationState* previous_;
public:
 LocalizationScope(GameLanguage,dream::mem::DcMemory&);
 ~LocalizationScope();
 LocalizationScope(const LocalizationScope&)=delete;
 LocalizationScope& operator=(const LocalizationScope&)=delete;
};
void set_original_dialogue(bool original) noexcept;
std::uint32_t english_line_inset(std::uint32_t script,std::uint32_t start,std::uint32_t supplied) noexcept;
float english_advance(std::uint32_t pointer) noexcept;
bool english_text(std::uint32_t pointer) noexcept;
void bind_english_ending_text(const std::uint8_t*,std::size_t);
std::uint32_t english_victory_offset(std::uint32_t original_table,std::uint32_t twice_quote_index);
void localize_resource_read(std::uint32_t lba,std::uint32_t sectors,
                            std::uint32_t destination,dream::mem::DcMemory&);
}
