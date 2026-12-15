#include "loading.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static unsigned checks;
static void check(int ok){++checks;if(!ok){fprintf(stderr,"Loading-screen check %u failed\n",checks);exit(1);}}
static void event(sh2 *cpu,uint32_t pc,uint16_t word){
 sh2 before=*cpu;alpha_saturn_loading_screen(cpu,pc,word);check(!memcmp(cpu,&before,sizeof(*cpu)));
}
int main(int argc,char **argv){
 if(argc!=2)return 2;
 saturn *s=calloc(1,sizeof(*s));check(s!=NULL);sh2 *cpu=&s->master;cpu->sys=s;cpu->r[15]=0x06007f00;cpu->r[4]=0x101;
 FILE *f=fopen(argv[1],"rb");check(f!=NULL);check(!fseek(f,0x3621e - 0x8000,SEEK_SET));
 check(fread(s->wram_h+0x3621e,1,0x39a,f)==0x39a);fclose(f);
 check(!alpha_saturn_loading_hide(s,1));check(alpha_saturn_loading_enable(s,1));
 event(cpu,0x603621e,0x644c);alpha_saturn_loading_status status;alpha_saturn_loading_status_get(s,&status);check(!status.screen_active && !status.screen_shows);
 check(alpha_saturn_loading_hide(s,1));event(cpu,0x2603621e,0x644c);alpha_saturn_loading_status_get(s,&status);check(status.screen_active && status.screen_shows==1 && !status.fault);
 check(!alpha_saturn_loading_enable(s,0));check(!alpha_saturn_loading_hide(s,0));
 cpu->r[15]-=4;event(cpu,0x6036584,0xb);alpha_saturn_loading_status_get(s,&status);check(status.screen_active && status.screen_returns==1 && !status.fault);
 alpha_saturn_loading_hidden_field(s);alpha_saturn_loading_hidden_field(s);alpha_saturn_loading_status_get(s,&status);check(status.hidden_fields==2);
 cpu->r[15]+=4;cpu->r[4]=0;event(cpu,0x603621e,0x644c);alpha_saturn_loading_status_get(s,&status);check(status.screen_active && status.screen_hides==1 && !status.fault);
 cpu->r[15]-=4;event(cpu,0x26036584,0xb);alpha_saturn_loading_status_get(s,&status);check(!status.screen_active && status.screen_returns==2 && !status.fault);
 check(alpha_saturn_loading_hide(s,0));event(cpu,0x603621e,0x644c);alpha_saturn_loading_status_get(s,&status);check(!status.screen_active && status.screen_shows==1);
 check(alpha_saturn_loading_hide(s,1));s->wram_h[0x36220]^=1;event(cpu,0x603621e,0x644c);alpha_saturn_loading_status_get(s,&status);check(status.fault && !status.screen_active);
 s->wram_h[0x36220]^=1;check(alpha_saturn_loading_enable(s,1));check(alpha_saturn_loading_hide(s,1));cpu->r[4]=1;cpu->r[15]=0x6007f00;
 event(cpu,0x603621e,0x644c);cpu->r[15]-=8;event(cpu,0x6036584,0xb);alpha_saturn_loading_status_get(s,&status);check(status.fault && status.screen_active && !status.screen_returns);
 alpha_saturn_loading_detach(s);alpha_saturn_loading_status_get(s,&status);check(!status.enabled && !status.screen_active);
 printf("{\"passed\":true,\"checks\":%u,\"cpu_state_unchanged\":true,\"nested_or_changed_context_rejected\":true,\"live_transition_acceptance\":false}\n",checks);
 free(s);return 0;
}
