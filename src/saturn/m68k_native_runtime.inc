/* Strict native sound dispatch. Every complete instruction byte sequence is
 * precompiled; unknown code stops rather than calling a decoder or executor.
 */
#include "m68k_native_registry.h"
#include <stdlib.h>
uint64_t alpha_sound_compiled_instructions;
static uint32_t alpha_sound_heads[8192];
static uint32_t *alpha_sound_next;
static unsigned alpha_sound_hash(uint32_t pc){return ((pc>>1)*2654435761u)>>19;}
static int alpha_sound_execute(m68k *m){
 if(!alpha_sound_next){
  if(!alpha_sound_entry_count || alpha_sound_entry_count>150000)exit(97);
  alpha_sound_next=calloc(alpha_sound_entry_count,sizeof(*alpha_sound_next));
  if(!alpha_sound_next)exit(97);
  for(unsigned i=0;i<alpha_sound_entry_count;++i){
   unsigned slot=alpha_sound_hash(alpha_sound_entries[i].pc);
   alpha_sound_next[i]=alpha_sound_heads[slot];alpha_sound_heads[slot]=i+1;
  }
 }
 uint32_t pc=m->pc&0x00ffffffu;
 if(!(pc&1) && pc<0x80000u){
  for(uint32_t i=alpha_sound_heads[alpha_sound_hash(pc)];i;i=alpha_sound_next[i-1]){
   const alpha_sound_entry *e=&alpha_sound_entries[i-1];if(e->pc!=pc)continue;
   unsigned word=0;
   while(word<e->length/2 && m68k_r16(m,m->pc+2*word)==e->words[word])++word;
   if(word==e->length/2){++alpha_sound_compiled_instructions;e->run(m);return !m->halted;}
  }
 }
 fprintf(stderr,"NATIVE_SOUND_STOP pc=%08x word=%04x cycles=%llu reason=unknown compiled instruction version\n",
  m->pc,m68k_r16(m,m->pc),(unsigned long long)m->cycles);
 m->halted=1;return 0;
}
uint32_t m68k_run(m68k *m,uint32_t cycles){
 uint64_t start=m->cycles,target=start+cycles;if(m->halted)return cycles;
 m->stepping=1;
 while(m->cycles<target){
  check_irq(m);if(m->halted || m->cycles>=target)break;
  if(m->stopped)m->cycles+=4;
  else if(!alpha_sound_execute(m))break;
 }
 m->stepping=0;return (uint32_t)(m->cycles-start);
}
int m68k_disasm(m68k *m,uint32_t pc,char *out,int size){
 snprintf(out,(size_t)size,".word %04X",m68k_r16(m,pc));return 2;
}
