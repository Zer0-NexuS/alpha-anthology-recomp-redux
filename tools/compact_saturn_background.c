/* Retain graphics input only. These files must never resume CPU execution. */
#include "saturn.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
int main(int argc,char **argv){
 if(argc!=3)return 2;saturn *s=malloc(sizeof(*s));FILE *in=fopen(argv[1],"rb");
 if(!s||!in||fread(s,1,sizeof(*s),in)!=sizeof(*s)||fgetc(in)!=EOF)return 2;fclose(in);
 unsigned char stage[64];memcpy(stage,s->wram_h+0xb0000,sizeof(stage));
 unsigned char phase[0x140];memcpy(phase,s->wram_h+0x5da70,sizeof(phase));
 memset(s->alpha_dram4,0,sizeof(s->alpha_dram4));memset(s->wram_l,0,sizeof(s->wram_l));memset(s->wram_h,0,sizeof(s->wram_h));memcpy(s->wram_h+0x5da70,phase,sizeof(phase));memcpy(s->wram_h+0xb0000,stage,sizeof(stage));
 memset(s->bios,0,sizeof(s->bios));memset(s->sound_ram,0,sizeof(s->sound_ram));
 memset(s->vdp1_fb,0,sizeof(s->vdp1_fb));memset(s->vdp1_meshfb,0,sizeof(s->vdp1_meshfb));memset(s->vdp1_interp_fb,0,sizeof(s->vdp1_interp_fb));memset(s->vdp1_interp_mesh,0,sizeof(s->vdp1_interp_mesh));
 s->cur=NULL;s->master.sys=s->slave.sys=NULL;s->sound_cpu.sys=NULL;s->vdp1_fb_override=s->vdp1_mesh_override=NULL;
 FILE *out=fopen(argv[2],"wb");int ok=out&&fwrite(s,1,sizeof(*s),out)==sizeof(*s)&&!fclose(out);free(s);return ok?0:2;
}
