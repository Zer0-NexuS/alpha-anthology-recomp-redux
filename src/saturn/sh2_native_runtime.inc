/* Native AOT driver. Device/cache/IRQ helpers are supplied separately.
 * Guest words are checked against precompiled PC/version entries. No opcode
 * decoder or generic instruction executor is available on this path.
 */
#include "sh2_native_registry.h"
#include "native_boot.h"
uint64_t alpha_sh2_compiled_instructions;
uint64_t alpha_sh2_folded_idle_instructions;
int alpha_sh2_idle_folding=1;
static sh2 *alpha_native_slice_cpu;
#include "idle_wait.inc"
#include "main_idle_wait.inc"
#define ALPHA_NATIVE_TABLE_BITS 21u
#define ALPHA_NATIVE_TABLE_SIZE (1u<<ALPHA_NATIVE_TABLE_BITS)
#define ALPHA_NATIVE_TABLE_MASK (ALPHA_NATIVE_TABLE_SIZE-1u)
static const alpha_sh2_native_entry *alpha_native_table[ALPHA_NATIVE_TABLE_SIZE];
static const alpha_sh2_native_entry *alpha_native_hot[1u<<16];
static int alpha_native_ready;
static unsigned alpha_native_hash(uint32_t pc,uint16_t word){
 uint64_t key=((uint64_t)(pc&0x07ffffffu)<<16)|word;
 return (unsigned)((key*11400714819323198485ull)>>(64u-ALPHA_NATIVE_TABLE_BITS));
}
static const alpha_sh2_native_entry *alpha_native_lookup_slow(uint32_t pc,uint16_t word){
 if(!alpha_native_ready){
  if(alpha_sh2_entry_count>ALPHA_NATIVE_TABLE_SIZE*7u/10u){fprintf(stderr,"Native SH2 registry capacity exceeded\n");exit(93);}
  for(unsigned n=0;n<alpha_sh2_entry_count;++n){
   const alpha_sh2_native_entry *entry=&alpha_sh2_entries[n];unsigned i=alpha_native_hash(entry->pc,entry->word);
   while(alpha_native_table[i])i=(i+1)&ALPHA_NATIVE_TABLE_MASK;
   alpha_native_table[i]=entry;
  }
  alpha_native_ready=1;
 }
 unsigned i=alpha_native_hash(pc,word);
 while(alpha_native_table[i]){
  const alpha_sh2_native_entry *e=alpha_native_table[i];
  if(e->pc==(pc&0x07ffffffu) && e->word==word)return e;
  i=(i+1)&ALPHA_NATIVE_TABLE_MASK;
 }
 return NULL;
}
static inline const alpha_sh2_native_entry *alpha_native_lookup(uint32_t pc,uint16_t word){
 uint32_t physical=pc&0x07ffffffu;
 unsigned slot=((physical>>1)^(physical>>17))&((1u<<16)-1);
 const alpha_sh2_native_entry *entry=alpha_native_hot[slot];
 /* The hardware fetch still runs first. A private stale cache line, new
  * overlay word, alias or host instance must never bypass these guards. */
 if(entry && entry->pc==physical && entry->word==word)return entry;
 entry=alpha_native_lookup_slow(physical,word);
 if(entry)alpha_native_hot[slot]=entry;
 return entry;
}
static int alpha_native_missing(sh2 *c,uint32_t pc,uint16_t word,const char *why){
 fprintf(stderr,"NATIVE_SH2_STOP core=%d pc=%08x word=%04x cycles=%llu reason=%s\n",
  c->is_slave,pc,word,(unsigned long long)c->cycles,why);
 c->halted=1;c->fault_pc=pc;c->fault=why;return 0;
}
/* Read the instruction word that the cache would supply, without warming a
 * speculative line. Only the two ordinary aliases of this fixed WRAM block
 * are eligible. The first real fetch has already taken place in sh2_step. */
static uint16_t alpha_idle_code_word(sh2 *c,uint32_t pc){
 if((pc>>29)==0u && (c->onchip[0x92]&1u)){
  unsigned set=(pc>>4)&63u;uint32_t tag=(pc>>10)&0x7ffffu;
  for(unsigned way=0;way<4;++way)if(c->cache_valid[set][way] && c->cache_tag[set][way]==tag){
   unsigned at=(way<<10)|(set<<4)|(pc&14u);
   return (uint16_t)((unsigned)c->cache_data[at]<<8|c->cache_data[at+1]);
  }
 }
 const uint8_t *p=c->sys->wram_h+((pc&0x07ffffffu)-0x06000000u);
 return (uint16_t)((unsigned)p[0]<<8|p[1]);
}
static int alpha_idle_fold(sh2 *c,uint32_t pc,uint16_t word){
 saturn *s=c->sys;
 if((pc&0x07ffffffu)==ALPHA_MAIN_IDLE_PC){
  if(!alpha_sh2_idle_folding || alpha_native_slice_cpu!=c || c->is_slave ||
     (pc>>29)>1u || word!=alpha_main_idle_words[0] ||
     c->cycles>=c->run_target || c->run_target-c->cycles<12u ||
     s->rrange_hi || s->wrange_hi)return 0;
  for(unsigned i=1;i<4;++i)if(alpha_idle_code_word(c,pc+i*2u)!=alpha_main_idle_words[i])return 0;
  const uint8_t *literal=s->wram_h+(ALPHA_MAIN_IDLE_LITERAL-0x06000000u);
  uint32_t address=(uint32_t)literal[0]<<24|(uint32_t)literal[1]<<16|(uint32_t)literal[2]<<8|literal[3];
  if(address!=ALPHA_MAIN_IDLE_POLL)return 0;
  const uint8_t *latch=s->wram_h+(ALPHA_MAIN_IDLE_POLL-0x06000000u);
  if(latch[0] || latch[1])return 0;
  uint64_t repeats=(c->run_target-c->cycles)/6u;
  if(repeats>0x1fffffffu)repeats=0x1fffffffu;
  /* Both original reads are ordinary WRAM with no device side effects.
   * Read-range instrumentation is excluded above. No other CPU, DMA or IRQ
   * changes this latch until the current scheduler slice returns. */
  (void)bus_r32(s,pc+(ALPHA_MAIN_IDLE_LITERAL-ALPHA_MAIN_IDLE_PC));
  (void)ifetch(s,c,pc+2);(void)bus_r16(s,address);
  (void)ifetch(s,c,pc+4);(void)ifetch(s,c,pc+6);
  c->r[3]=address;c->r[0]=0;c->sr|=1u;c->cycles+=repeats*6u;
  alpha_sh2_compiled_instructions+=repeats*4u;
  alpha_sh2_folded_idle_instructions+=repeats*4u;
  return (int)(repeats*4u);
 }
 if(!alpha_sh2_idle_folding || alpha_native_slice_cpu!=c || !c->is_slave ||
    (pc&0x07ffffffu)!=ALPHA_IDLE_PC || (pc>>29)>1u || word!=alpha_idle_words[0] ||
    c->cycles>=c->run_target || c->run_target-c->cycles<14u ||
    s->rrange_hi || s->wrange_hi || c->r[12]!=0xfffffe11u || c->r[13]!=0x80u ||
    (c->onchip[0x11]&0x80u))return 0;
 for(unsigned i=1;i<5;++i)if(alpha_idle_code_word(c,pc+i*2u)!=alpha_idle_words[i])return 0;
 uint64_t repeats=(c->run_target-c->cycles)/7u;
 if(repeats>0x19999999u)repeats=0x19999999u; /* positive int instruction result */
 /* Both lines are fetched in their original order once. Further complete
  * iterations touch those same distinct sets: their final cache/page state
  * is idempotent. FTCSR is a read-only latch until the scheduler advances. */
 for(unsigned i=1;i<5;++i)(void)ifetch(s,c,pc+i*2u);
 c->r[3]=0;c->sr&=~1u;c->cycles+=repeats*7u;
 alpha_sh2_compiled_instructions+=repeats*5u;
 alpha_sh2_folded_idle_instructions+=repeats*5u;
 return (int)(repeats*5u);
}
int alpha_native_slot(sh2 *c,uint32_t pc){
 uint16_t word=ifetch(c->sys,c,pc);
 const alpha_sh2_native_entry *entry=alpha_native_lookup(pc,word);
 if(!entry || !entry->slot)return alpha_native_missing(c,pc,word,"missing or illegal compiled delay slot");
 ++alpha_sh2_compiled_instructions;
 return entry->slot(c,pc);
}
int sh2_step(sh2 *c){
 saturn *s=c->sys;
 if(c->halted)return 0;
 s->cur=c;
 uint8_t previous=s->cpu_bus_active;s->cpu_bus_active=1;
 if(s->pending_ckchg==2 && c==&s->master){
  s->pending_ckchg=0;s->scu_ipend=0;
  c->r[15]-=4;bus_w32(s,c->r[15],c->sr);
  c->r[15]-=4;bus_w32(s,c->r[15],c->pc);
  c->pc=bus_r32(s,c->vbr+11u*4u);c->sleeping=0;
  s->cpu_bus_active=previous;return 1;
 }
 take_interrupt(c);
 if(c->sleeping){++c->cycles;s->cpu_bus_active=previous;return 1;}
 uint32_t pc=c->pc;
 if(s->hle_active && (pc&0x07ffffffu)==0x00200000u && alpha_saturn_skip_movie(c)){
  s->cpu_bus_active=previous;return 1;
 }
 if(s->hle_active && (pc&0x07ff0000u)==ALPHA_SATURN_SYSTEM_BASE){
  int result=alpha_saturn_system_step(c);s->cpu_bus_active=previous;return result;
 }
 if(pc&1){s->cpu_bus_active=previous;return alpha_native_missing(c,pc,0,"unaligned compiled entry");}
 uint16_t word=ifetch(s,c,pc);
 const alpha_sh2_native_entry *entry=alpha_native_lookup(pc,word);
 int result;
 if(!entry)result=alpha_native_missing(c,pc,word,"unknown compiled PC/opcode version");
 else if((result=alpha_idle_fold(c,pc,word))==0){++alpha_sh2_compiled_instructions;result=entry->run(c);}
 s->cpu_bus_active=previous;
 return result;
}
uint64_t sh2_run(sh2 *c,uint64_t cycles){
#ifdef ALPHA_SATURN_LOADING_PROFILE
 extern void alpha_saturn_loading_profile(sh2 *,uint64_t);
 alpha_saturn_loading_profile(c,cycles);
#endif
 c->run_target+=cycles;
 sh2 *previous_slice_cpu=alpha_native_slice_cpu;alpha_native_slice_cpu=c;
 uint64_t done=0;
 while(c->cycles<c->run_target && !c->halted){
  if(c->sleeping && !(c==&c->sys->master && c->sys->pending_ckchg==2)){
   saturn *s=c->sys;s->cur=c;uint8_t active=s->cpu_bus_active;s->cpu_bus_active=1;
   take_interrupt(c);s->cpu_bus_active=active;
   if(c->sleeping){uint64_t idle=c->run_target-c->cycles;c->cycles+=idle;done+=idle;break;}
  }
  int n=sh2_step(c);if(!n)break;done+=(unsigned)n;
 }
 alpha_native_slice_cpu=previous_slice_cpu;return done;
}
void sh2_report_ophist(FILE *f){if(f)fprintf(f,"Native compiled instructions: %llu\n",(unsigned long long)alpha_sh2_compiled_instructions);}
