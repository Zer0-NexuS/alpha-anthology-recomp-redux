#include "runtime_diagnostics.h"
#include "loading.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static unsigned checks;
static void check(int ok){++checks;if(!ok){fprintf(stderr,"Loading check %u failed\n",checks);exit(1);}}
static saturn *machine(alpha_saturn_runtime *r){return (saturn *)alpha_saturn_diagnostic_machine(r);}
static void play(saturn *s,unsigned fad,unsigned sectors){
 s->cd.cmd_stage[0]=0x1080u|((fad>>16)&0x7fu);s->cd.cmd_stage[1]=fad;
 s->cd.cmd_stage[2]=0x0080u|((sectors>>16)&0x7fu);s->cd.cmd_stage[3]=sectors;
 cdb_execute(s);
}
static unsigned transfer(saturn *s,unsigned char *out,unsigned *fads,unsigned count){
 unsigned fields=0,received=0;
 while(s->cd.playing && fields<1000){
  s->clk+=478800;s->master.cycles=s->clk;cdb_tick(s);++fields;
  unsigned n=s->cd.part_sectors[0];check(n<=CD_PART_SECTORS && received+n<=count);
  memcpy(out+received*2048u,s->cd.part[0],n*2048u);memcpy(fads+received,s->cd.part_fad[0],n*sizeof(*fads));
  received+=n;s->cd.part_sectors[0]=0;s->cd.part_bytes[0]=0;
 }
 check(received==count && !s->cd.playing && !s->cd.cdda_play);return fields;
}
int main(int argc,char **argv){
 if(argc!=4)return 2;
 char error[256];
 alpha_saturn_runtime *a=alpha_saturn_create(argv[1],argv[2],error,sizeof(error));
 alpha_saturn_runtime *b=alpha_saturn_create(argv[1],argv[2],error,sizeof(error));check(a&&b);
 saturn *normal=machine(a),*fast=machine(b);
 check(alpha_saturn_diagnostic_loading(a,0));
 FILE *source=fopen(argv[3],"rb");check(source!=NULL);unsigned char context[128];
 check(!fseek(source,0x6044480u-0x6008000u,SEEK_SET));check(fread(context,1,sizeof(context),source)==sizeof(context));fclose(source);
 memcpy(normal->wram_h+0x44480,context,sizeof(context));memcpy(fast->wram_h+0x44480,context,sizeof(context));
 check(alpha_saturn_diagnostic_loading(b,1));
 fast->cd.cmd_stage[0]=0x1080;fast->cd.cmd_stage[1]=428;fast->cd.cmd_stage[2]=0x80;fast->cd.cmd_stage[3]=954;
 fast->master.pr=0x3d9e;alpha_saturn_loading_command(fast,0x10);check(!alpha_saturn_loading_quota(fast));
 check(alpha_saturn_loading_period(fast,384000)==384000);
 fast->master.pr=0x260444b8;alpha_saturn_loading_command(fast,0x10);check(alpha_saturn_loading_quota(fast)==CD_PART_SECTORS);
 check(alpha_saturn_loading_period(fast,384000)==4096);check(alpha_saturn_loading_period(fast,1024)==1024);
 fast->cd.cdda_play=1;check(!alpha_saturn_loading_quota(fast));fast->cd.cdda_play=0;
 alpha_saturn_loading_command(fast,0x74);check(!alpha_saturn_loading_quota(fast));
 fast->cd.cmd_stage[1]=56565;fast->cd.cmd_stage[3]=2080;alpha_saturn_loading_command(fast,0x10);check(!alpha_saturn_loading_quota(fast));
 check(alpha_saturn_loading_period(fast,384000)==384000);
 fast->cd.cmd_stage[1]=166;fast->cd.cmd_stage[3]=1;alpha_saturn_loading_command(fast,0x10);check(!alpha_saturn_loading_quota(fast));
 normal->master.pr=fast->master.pr=0x60444b8;play(normal,428,954);play(fast,428,954);
 check(normal->cd.fad==428 && fast->cd.fad==428 && !normal->cd.part_sectors[0] && !fast->cd.part_sectors[0]);
 uint16_t reply[4];for(unsigned i=0;i<4;++i)reply[i]=fast->cdb_reg[(0x18u+i*4u)/2u];
 uint64_t reports=fast->cd.periodic_count;
 fast->cd.processing_cmd=1;fast->cd.last_peri_cy=0;fast->master.cycles=100000;
 cdb_periodic_maybe(fast);check(fast->cd.periodic_count==reports && !fast->cd.last_peri_cy);
 for(unsigned i=0;i<4;++i)check(reply[i]==fast->cdb_reg[(0x18u+i*4u)/2u]);
 fast->cd.processing_cmd=0;fast->cd.resp_fresh=1;cdb_periodic_maybe(fast);
 check(fast->cd.last_peri_cy==100000 && fast->cd.periodic_count==reports);
 fast->master.cycles=104095;cdb_periodic_maybe(fast);check(fast->cd.periodic_count==reports);
 fast->master.cycles=104096;cdb_periodic_maybe(fast);check(fast->cd.periodic_count==reports+1);
 fast->cd.cmd_stage[1]=56565;fast->cd.cmd_stage[3]=2080;alpha_saturn_loading_command(fast,0x10);
 fast->master.cycles=108192;cdb_periodic_maybe(fast);check(fast->cd.periodic_count==reports+1);
 check(fast->cd.last_peri_cy==108192); /* the periodic reply also gets its pickup window */
 fast->master.cycles=108192+381818;cdb_periodic_maybe(fast);check(fast->cd.periodic_count==reports+2);
 /* Restore the resource request for the independent sector comparison. */
 alpha_saturn_loading_enable(fast,1);fast->master.pr=0x60444b8;play(fast,428,954);
 size_t bytes=954u*2048u;unsigned char *one=malloc(bytes),*two=malloc(bytes);unsigned *fad1=malloc(954u*4u),*fad2=malloc(954u*4u);check(one&&two&&fad1&&fad2);
 unsigned paced=transfer(normal,one,fad1,954),accelerated=transfer(fast,two,fad2,954);
 check(accelerated<paced);check(!memcmp(one,two,bytes));check(!memcmp(fad1,fad2,954u*4u));
 check(normal->cd.fad==fast->cd.fad && normal->cd.status==fast->cd.status);
 for(unsigned i=0;i<954;++i)check(fad1[i]==428+i);
 for(unsigned p=1;p<CD_NUM_PARTS;++p)check(!normal->cd.part_sectors[p] && !fast->cd.part_sectors[p]);
 alpha_saturn_loading_status status;alpha_saturn_loading_status_get(fast,&status);check(!status.fault && status.requests==1);
 fast->wram_h[0x44480]^=1;alpha_saturn_loading_command(fast,0x10);alpha_saturn_loading_status_get(fast,&status);check(status.fault && !alpha_saturn_loading_quota(fast));
 check(alpha_saturn_diagnostic_loading(b,0));check(!alpha_saturn_loading_quota(fast));
 printf("{\"passed\":true,\"checks\":%u,\"paced_fields\":%u,\"accelerated_fields\":%u,\"identical_sector_bytes\":%zu,\"identical_sector_addresses\":954,\"firmware_and_audio_excluded\":true,\"request_reply_still_deferred\":true,\"reply_pickup_window_verified\":true}\n",checks,paced,accelerated,bytes);
 free(one);free(two);free(fad1);free(fad2);alpha_saturn_destroy(a);alpha_saturn_destroy(b);return 0;
}
