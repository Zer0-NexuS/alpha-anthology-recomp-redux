/* Public synthetic program: native registry, aliases, cache versions, IRQ and NMI. */
#include "saturn.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static saturn s;
static FILE *out;
static unsigned checks,stage;
static void check(int ok,const char *why){++checks;if(!ok){fprintf(stderr,"FAIL %s\n",why);exit(2);}}
static void write_bytes(const void *p,size_t n){if(fwrite(p,1,n,out)!=n)exit(3);}
static void snapshot(void){
 sh2 *c=&s.master;
 uint32_t data[30];memcpy(data,c->r,sizeof(c->r));
 data[16]=c->pc;data[17]=c->pr;data[18]=c->sr;data[19]=c->gbr;data[20]=c->vbr;
 data[21]=c->mach;data[22]=c->macl;data[23]=c->sleeping;data[24]=c->halted;
 data[25]=c->cycles;data[26]=c->cycles>>32;data[27]=s.pending_ckchg;data[28]=s.scu_ipend;data[29]=++stage;
 write_bytes(data,sizeof(data));write_bytes(c->onchip,sizeof(c->onchip));
 write_bytes(c->cache_data,sizeof(c->cache_data));write_bytes(c->cache_tag,sizeof(c->cache_tag));
 write_bytes(c->cache_valid,sizeof(c->cache_valid));write_bytes(c->cache_lru,sizeof(c->cache_lru));
}
static void program(uint32_t pc){
 sh2 *c=&s.master;c->pc=pc;c->pr=0x0bad0020;
 unsigned steps=0;while(c->pc!=0x0bad0020 && steps++<32){check(sh2_step(c)>0,"compiled/reference step");snapshot();}
 check(c->pc==0x0bad0020,"program returns");check(c->r[3]==4,"branch delay result");
}
int main(int argc,char **argv){
 if(argc!=2)return 1;out=fopen(argv[1],"wb");if(!out)return 1;
 const uint16_t code[]={0xe001,0xe1ff,0x301c,0x7001,0x4010,0x8901,0xe205,0x0009,
                       0xe303,0xa002,0x7301,0xe300,0x0009,0x000b,0x0009};
 saturn_init(&s);for(unsigned i=0;i<15;++i)bus_w16(&s,0x06004000+2*i,code[i]);
 bus_w16(&s,0x06004100,0x0009);bus_w16(&s,0x06004102,0x002b);bus_w16(&s,0x06004104,0x0009);
 sh2_reset(&s.master,&s,0,0x06004000,0x060ff000);
 program(0x26004000);check(s.master.r[0]==0 && s.master.r[2]==0,"cache-through PC-relative branch aliases");
 bus_w8(&s,0xfffffe92,1);s.master.r[2]=0;
 program(0x06004000);check(s.master.r[0]==0,"cached program");
 bus_w16(&s,0x26004000,0xe007);
 program(0x06004000);check(s.master.r[0]==0,"cache-through store preserves private cached instructions");
 bus_w32(&s,0x46004000,0);
 program(0x06004000);check(s.master.r[0]==6 && s.master.r[2]==5,"purged cache selects alternate precompiled version");
 bus_w32(&s,0x06000100,0x06004100);s.master.vbr=0x06000000;s.master.pc=0x06004000;s.master.sr=0;
 s.scu_reg[0xa0>>2]=0xfffffffeu;s.scu_ipend=1;
 uint32_t old_sp=s.master.r[15];
 check(sh2_step(&s.master)>0,"IRQ handler first instruction");snapshot();
 check(s.master.pc==0x06004102 && s.master.r[15]==old_sp-8,"IRQ enters compiled handler and preserves stack");
 check(sh2_step(&s.master)>0,"compiled RTE and delay slot");snapshot();
 check(s.master.pc==0x06004000 && s.master.r[15]==old_sp && s.master.sr==0,"RTE restores architectural state");
 bus_w32(&s,0x0600002c,0x06004100);s.master.sleeping=1;s.pending_ckchg=2;s.ckchg_cmd=0x0e;
 check(sh2_step(&s.master)>0,"clock-change NMI");snapshot();
 check(s.master.pc==0x06004100 && !s.master.sleeping && s.master.r[15]==old_sp-8,"NMI wakes core and vectors");
 check(sh2_step(&s.master)>0,"NMI handler NOP");snapshot();
 check(sh2_step(&s.master)>0,"NMI handler RTE");snapshot();
 check(s.master.pc==0x06004000 && s.master.r[15]==old_sp,"NMI return");
 bus_w16(&s,0x06024002,0xe009);s.master.pc=0x06004000;
 check(sh2_step(&s.master)>0 && s.master.r[0]==7,"first compiled address after IRQ/NMI");snapshot();
 s.master.pc=0x06024002;
 check(sh2_step(&s.master)>0 && s.master.r[0]==9,"conflicting address selects its own compiled instruction");snapshot();
 s.master.pc=0x06004000;
 check(sh2_step(&s.master)>0 && s.master.r[0]==7,"original address remains valid after conflicting entry");snapshot();
 write_bytes(s.wram_h,sizeof(s.wram_h));check(fclose(out)==0,"snapshot closes");
#ifdef ALPHA_NATIVE_SH2
 bus_w16(&s,0x26004000,0xe00b);bus_w32(&s,0x46004000,0);s.master.pc=0x06004000;
 check(sh2_step(&s.master)==0 && s.master.halted && s.master.fault_pc==0x06004000,"unknown version stops without CPU fallback");
#endif
 printf("{\"checks\":%u,\"snapshots\":%u,\"passed\":true}\n",checks,stage);
 return 0;
}
