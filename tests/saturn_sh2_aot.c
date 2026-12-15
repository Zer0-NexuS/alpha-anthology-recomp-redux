/* Compare generated instruction code against the separate original decoder.
 * This suite deliberately does not claim fetch/cache/interrupt timing parity.
 */
#include "generated.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static saturn native_system,reference_system;
static unsigned checks;
static void check(int ok,const char *what){++checks;if(!ok){fprintf(stderr,"FAIL %s\n",what);exit(1);}}
static int native_step(sh2 *c){
 c->sys->cur=c;c->sys->cpu_bus_active=1;
 int n=0;
 switch(c->pc){
 case 0x06004000:n=alpha_sh2_06004000(c);break;
 case 0x06004002:n=alpha_sh2_06004002(c);break;
 case 0x06004004:n=alpha_sh2_06004004(c);break;
 case 0x06004006:n=alpha_sh2_06004006(c);break;
 case 0x06004008:n=alpha_sh2_06004008(c);break;
 case 0x0600400a:n=alpha_sh2_0600400a(c);break;
 case 0x0600400c:n=alpha_sh2_0600400c(c);break;
 case 0x0600400e:n=alpha_sh2_0600400e(c);break;
 case 0x06004010:n=alpha_sh2_06004010(c);break;
 case 0x06004012:n=alpha_sh2_06004012(c);break;
 case 0x06004014:n=alpha_sh2_06004014(c);break;
 case 0x06004016:n=alpha_sh2_06004016(c);break;
 case 0x06004018:n=alpha_sh2_06004018(c);break;
 case 0x0600401a:n=alpha_sh2_0600401a(c);break;
 case 0x0600401c:n=alpha_sh2_0600401c(c);break;
 }
 c->sys->cpu_bus_active=0;return n;
}
int main(void){
 const uint16_t code[]={0xe001,0xe1ff,0x301c,0x7001,0x4010,0x8901,0xe205,0x0009,
                       0xe303,0xa002,0x7301,0xe300,0x0009,0x000b,0x0009};
 saturn_init(&native_system);saturn_init(&reference_system);
 for(unsigned i=0;i<sizeof(code)/sizeof(*code);++i){
  bus_w16(&native_system,0x06004000+2*i,code[i]);
  bus_w16(&reference_system,0x06004000+2*i,code[i]);
 }
 sh2 *a=&native_system.master,*b=&reference_system.master;
 sh2_reset(a,&native_system,0,0x06004000,0x060ff000);
 sh2_reset(b,&reference_system,0,0x06004000,0x060ff000);
 a->pr=b->pr=0x0bad0020;
 unsigned steps=0;
 while(a->pc!=0x0bad0020 && steps<32){
  int na=native_step(a),nb=sh2_step(b);
  check(na>0 && na==nb,"retired instruction count including delay slot");
  check(a->pc==b->pc,"control flow");check(a->pr==b->pr,"procedure return");
  check(a->sr==b->sr,"status register");check(a->gbr==b->gbr && a->vbr==b->vbr,"base registers");
  check(a->mach==b->mach && a->macl==b->macl,"accumulator");
  check(!memcmp(a->r,b->r,sizeof(a->r)),"all general registers");++steps;
 }
 check(steps==9,"expected program path length");
 check(a->r[0]==0 && a->r[1]==0xffffffff && a->r[2]==0 && a->r[3]==4,"independent arithmetic and skipped-instruction result");
 check(a->pc==0x0bad0020 && (a->sr&SR_T),"expected return and T flag");
 a->pc=0x0600ffff;check(native_step(a)==0,"unknown entry has no decoder fallback");
 printf("{\"checks\":%u,\"passed\":true,\"compiled_functions\":15,\"timing_verified\":false}\n",checks);
 return 0;
}
