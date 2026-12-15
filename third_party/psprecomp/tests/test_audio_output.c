/* PCM device bridge and original three/four-argument PSP output ABIs. */
#include <psprecomp/hle.h>
#include <stdio.h>
#include <stdlib.h>
#define CHECK(c) do{++checks;if(!(c)){fprintf(stderr,"audio check %u line %d: %s\n",checks,__LINE__,#c);exit(1);}}while(0)
static unsigned checks;
typedef struct {unsigned calls,channel,frames,format,left,right;int16_t first,second;} capture;
static void output(unsigned ch,const int16_t *pcm,unsigned n,unsigned format,unsigned left,unsigned right,void *context){
    capture *c=context;CHECK(c!=NULL);c->calls++;c->channel=ch;c->frames=n;c->format=format;c->left=left;c->right=right;c->first=pcm[0];c->second=pcm[1];
}
static uint32_t queued(unsigned ch,void *context){CHECK(context!=NULL);return ch==3?23:0;}
static uint32_t call(uint32_t nid,uint32_t a,uint32_t b,uint32_t c,uint32_t d){
    psp_cpu.r[4]=a;psp_cpu.r[5]=b;psp_cpu.r[6]=c;psp_cpu.r[7]=d;psp_hle_call(nid);return psp_cpu.r[2];
}
int main(void){
    CHECK(psp_mem_init()==0);psp_cpu_reset();psp_hle_init();capture c={0};const uint32_t p=0x08801000;
    for(unsigned i=0;i<256;i++)psp_write16(p+2*i,(uint16_t)(int16_t)(i?456:-123));
    psp_audio_set_output(output,queued,&c);
    CHECK(call(0x5EC81C55,3,64,0,0)==3);
    CHECK(call(0xE2D56B2D,3,0x4000,0x8000,p)==64);
    CHECK(c.calls==1&&c.channel==3&&c.frames==64&&c.format==0);
    CHECK(c.left==0x4000&&c.right==0x8000&&c.first==-123&&c.second==456);
    CHECK(call(0x136CAF51,3,0x8000,p,0)==64);
    CHECK(c.calls==2&&c.left==0x8000&&c.right==0x8000&&c.first==-123);
    CHECK(call(0x13F592BC,3,0x8000,0x4000,p)==64);
    CHECK(c.calls==3&&c.right==0x4000&&c.first==-123);
    CHECK(call(0x13F592BC,3,~0u,0x4000,p)==0x8026000Bu);CHECK(c.calls==3);
    CHECK(call(0xB011922F,3,0,0,0)==23);
    CHECK(call(0x95FD0C2D,3,0x10,0,0)==0);
    CHECK(call(0xCB2E439E,3,128,0,0)==0);
    CHECK(call(0xB7E1D8E7,3,0x1000,0x2000,0)==0);
    CHECK(call(0xE2D56B2D,3,~0u,~0u,p)==128);
    CHECK(c.calls==4&&c.frames==128&&c.format==0x10&&c.left==0x1000&&c.right==0x2000);
    CHECK(call(0x95FD0C2D,3,0x20,0,0)==0x80260007u);
    CHECK(call(0x6FC46853,3,0,0,0)==0);
    CHECK(call(0xE2D56B2D,3,0x8000,0x8000,p)==0x80260008u);CHECK(c.calls==4);
    CHECK(psp_mem_bad_access==0);CHECK(psp_hle_unimplemented_calls()==0);
    psp_misc_reset();CHECK(call(0x5EC81C55,3,64,0,0)==3);CHECK(call(0xE2D56B2D,3,0x8000,0x8000,p)==64);CHECK(c.calls==4);
    printf("Native audio output: %u ABI/device-transfer checks passed\n",checks);psp_mem_free();return 0;
}
