#pragma once
#include "saturn.h"
#include <stdint.h>
typedef int (*alpha_sh2_native_function)(sh2 *);
typedef int (*alpha_sh2_native_slot_function)(sh2 *,uint32_t);
typedef struct {
 uint32_t pc;
 uint16_t word,flags;
 alpha_sh2_native_function run;
 alpha_sh2_native_slot_function slot;
} alpha_sh2_native_entry;
extern const alpha_sh2_native_entry alpha_sh2_entries[];
extern const unsigned alpha_sh2_entry_count;
extern uint64_t alpha_sh2_compiled_instructions;
int alpha_native_slot(sh2 *,uint32_t);
