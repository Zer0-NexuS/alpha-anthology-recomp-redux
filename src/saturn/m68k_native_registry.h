#pragma once
#include <stdint.h>
#include "m68k.h"
typedef struct {
 uint32_t pc;
 uint16_t words[5];
 uint8_t length;
 void (*run)(m68k *);
} alpha_sound_entry;
extern const alpha_sound_entry alpha_sound_entries[];
extern const unsigned alpha_sound_entry_count;
extern uint64_t alpha_sound_compiled_instructions;
