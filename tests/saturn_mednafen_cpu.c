/* Behavioral checks at the public CPU/bus boundary. No generated AOT object. */
#include "saturn.h"
#include "mednafen_cpu.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static unsigned checks;
#define CHECK(x) do{++checks;if(!(x)){fprintf(stderr,"Mednafen adapter check %u failed: %s, line %d\n",checks,#x,__LINE__);exit(1);}}while(0)
static void word(saturn *s,unsigned at,unsigned v){s->wram_h[at]=v>>8;s->wram_h[at+1]=v;}
static void longword(saturn *s,unsigned at,unsigned v){word(s,at,v>>16);word(s,at+2,v);}
static void store_cpu(saturn *s,unsigned address,unsigned value,unsigned size){
 word(s,0x5000,0xd101);word(s,0x5002,0x2100+(size==4?2:size==2?1:0));word(s,0x5004,0xaffe);word(s,0x5006,9);longword(s,0x5008,address);
 s->master.pc=0x06005000;s->master.r[0]=value;sh2_run(&s->master,256);CHECK(!s->master.halted);
}
static unsigned load_cpu(saturn *s,unsigned address,unsigned size){
 word(s,0x5000,0xd101);word(s,0x5002,0x6210+(size==4?2:size==2?1:0));word(s,0x5004,0xaffe);word(s,0x5006,9);longword(s,0x5008,address);
 s->master.pc=0x06005000;sh2_run(&s->master,256);CHECK(!s->master.halted);return s->master.r[2];
}
int main(void){
 saturn *s=calloc(1,sizeof(*s)),*other=calloc(1,sizeof(*other));CHECK(s&&other);saturn_init(s);saturn_init(other);
 const unsigned code[]={0xe0fb,0xe107,0x301c,0xd206,0x2202,0x6320,0x6422,0xe501,0xa001,0x7503,0xe563,0x0009,0xaffe,0x0009};
 for(unsigned i=0;i<sizeof(code)/sizeof(code[0]);++i)word(s,0x4000+i*2,code[i]);longword(s,0x4020,0x06010000);
 sh2_reset(&s->master,s,0,0x06004000,0x06080000);sh2_run(&s->master,1024);
 CHECK(!s->master.halted);CHECK(s->master.r[0]==2);CHECK(s->master.r[3]==0);CHECK(s->master.r[4]==2);CHECK(s->master.r[5]==4);
 CHECK(bus_r32(s,0x06010000)==2);CHECK(s->master.pc==0x06004018||s->master.pc==0x0600401a);
 CHECK(s->master.cycles>=1024&&s->master.cycles<1100);
 // A second instance and core must not consume the first instance's state.
 word(other,0x4000,0xe009);word(other,0x4002,0xaffe);word(other,0x4004,0x0009);
 sh2_reset(&other->master,other,0,0x06004000,0x06080000);sh2_run(&other->master,64);CHECK(other->master.r[0]==9);
 sh2_run(&s->master,64);CHECK(s->master.r[0]==2);CHECK(bus_r32(s,0x06010000)==2);
 // Real external vector/stack/RTE handling through Mednafen's exception path.
 s->master.vbr=0x06000000;s->master.sr=0;longword(s,0x100,0x06004100);
 word(s,0x4100,0xe72a);word(s,0x4102,0x002b);word(s,0x4104,0x0009);
 s->scu_reg[0xa0/4]=0;s->scu_ipend=1;sh2_run(&s->master,256);
 CHECK(!s->master.halted);CHECK(s->master.r[7]==42);CHECK(s->master.r[15]==0x06080000);CHECK(s->scu_ipend==0);CHECK(s->master.sr==0);
 struct alpha_mednafen_stats stats;alpha_mednafen_stats_get(s,&stats);CHECK(stats.instructions[0]>100);CHECK(stats.instructions[1]==0);
 CHECK(alpha_sh2_compiled_instructions==0);
 s->master.pc=0x06004000;CHECK(sh2_step(&s->master)==1);CHECK(s->master.r[0]==0xfffffffbu);
 // CPU-owned timer capture, including the external MINIT/SINIT adapter.
 store_cpu(s,0xfffffe10,0x80,1);alpha_mednafen_capture(&s->master);
 CHECK(load_cpu(s,0xfffffe11,1)&0x80);
 // Mednafen's own DMAC copies four words through the host bus.
 for(unsigned i=0;i<4;++i)bus_w32(s,0x06012000+i*4,0x12340000+i);
 store_cpu(s,0xffffff80,0x06012000,4);store_cpu(s,0xffffff84,0x06013000,4);
 store_cpu(s,0xffffff88,4,4);store_cpu(s,0xffffff8c,0x5801,4);store_cpu(s,0xffffffb0,1,4);
 sh2_run(&s->master,1024);
 for(unsigned i=0;i<4;++i)CHECK(bus_r32(s,0x06013000+i*4)==0x12340000+i);
 CHECK(load_cpu(s,0xffffff88,4)==0);CHECK(load_cpu(s,0xffffff8c,4)&2);
 // Preserve actual non-coherent data-cache behavior. The host's ordinary raw
 // device/DMA writes must not silently invalidate the other CPU's cache.
 store_cpu(s,0xfffffe92,3,1);bus_w32(s,0x06015000,0x11223344);
 CHECK(load_cpu(s,0x06015000,4)==0x11223344);bus_w32(s,0x06015000,0x55667788);
 CHECK(load_cpu(s,0x06015000,4)==0x11223344);
 store_cpu(s,0xfffffe92,0x13,1);CHECK(load_cpu(s,0x06015000,4)==0x55667788);
 alpha_mednafen_detach(s);alpha_mednafen_detach(other);free(s);free(other);
 printf("{\"passed\":true,\"checks\":%u,\"backend\":\"Mednafen 1.32.1 SH7095 interpreter\",\"aot_main_objects\":0}\n",checks);return 0;
}
