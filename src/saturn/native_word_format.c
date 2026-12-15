/* Native diagnostic word display. No opcode decoding or CPU execution. */
#include "sh2_isa.h"
#include <stdio.h>
__attribute__((weak)) const sh2_pat *sh2_format(uint16_t word,uint32_t pc,char *out){
 static const sh2_pat literal={0};(void)pc;
 snprintf(out,64,".word 0x%04x",word);return &literal;
}
