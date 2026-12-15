/* Isolated retail UI construction plus ordered hardware/native raster. The
 * fixture supplies original code/data; no captured machine is resumed. */
#include "saturn.h"
#include "viewport.h"
#include "canvas.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static unsigned checks,portrait_pixels,cases;
static void check(int ok,const char *why){
 ++checks;if(!ok){fprintf(stderr,"Health check %u: %s\n",checks,why);exit(2);}
}
static unsigned word(const uint8_t *p){return (unsigned)p[0]<<8|p[1];}
static void put16(uint8_t *p,unsigned value){p[0]=value>>8;p[1]=value;}
static void high16(saturn *s,unsigned at,unsigned value){put16(s->wram_h+at-0x06000000u,value);}
static void high32(saturn *s,unsigned at,unsigned value){high16(s,at,value>>16);high16(s,at+2,value);}
typedef struct {saturn *s;alpha_saturn_canvas *canvas;uint32_t *pixels;unsigned width,packets;uint64_t roles[10];} scene;
static void list(saturn *s,unsigned root){
 high32(s,0x0600701c,root);sh2_reset(&s->master,s,0,0x060169e6,0x06007f00);
 s->master.sr=0xf0;s->master.pr=0x06007f80;s->master.r[4]=0x06007000;
 unsigned steps=0;
 while(s->master.pc!=0x06007f80){check(++steps<200000&&sh2_step(&s->master)>0,"execute original compiled HUD renderer");}
 alpha_saturn_viewport_status status;alpha_saturn_viewport_status_get(s,&status);
 check(!status.fault,"HUD producer code/data guards pass");
}
static scene draw(const saturn *fixture,unsigned hardware,unsigned width,unsigned flags,unsigned life){
 scene out={0};out.s=malloc(sizeof(*out.s));out.pixels=malloc(512u*224u*4u);out.width=width;
 check(out.s&&out.pixels,"allocate UI scene");memcpy(out.s,fixture,sizeof(*out.s));saturn *s=out.s;
 s->vdp2_reg[0]=0x8000u|(hardware==352);s->cur=NULL;s->pending_ckchg=0;s->scu_ipend=0;s->fb_draw=0;
 memset(s->vdp1_fb,0,sizeof(s->vdp1_fb));memset(s->vdp1_meshfb,0,sizeof(s->vdp1_meshfb));
 high16(s,0x060793b0,-(384-(int)hardware)/2);high16(s,0x060793b2,-12);high16(s,0x060694fc,0);
 /* Vary only legal original widget coordinates. Full health is 125 logical
  * units on either side of the immutable central anchor. */
 for(unsigned n=4;n<8;++n){
  unsigned a=0x0607bc28u+n*24u;
  unsigned outer=n<6?175u-life:208u+life,inner=n<6?175u:208u;
  high16(s,a+8,outer);high16(s,a+12,inner);high16(s,a+16,outer);high16(s,a+20,inner);
 }
 check(alpha_saturn_viewport_width(s,width)&&alpha_saturn_viewport_features(s,flags),"set exact UI policy");
 list(s,0x0607c24c);list(s,0x0607bc20);
 out.packets=word(s->wram_h+0x694fc);check(out.packets>0&&out.packets<256,"bounded retail packets");
 memcpy(s->vdp1_vram,s->wram_h+0x69500,out.packets*32u);put16(s->vdp1_vram+out.packets*32u,0x8000);
 out.canvas=alpha_saturn_canvas_create(s);check(out.canvas&&alpha_saturn_canvas_viewport(out.canvas,width),"create native UI raster");
 alpha_saturn_canvas_bind(out.canvas);vdp1_execute(s);alpha_saturn_canvas_unbind(out.canvas);
 s->fb_draw^=1;int w,h;
 check(alpha_saturn_canvas_frame(out.canvas,out.pixels,512u*224u,&w,&h)&&w==(int)width&&h==224,"compose native UI image");
 uint64_t produced,matched;alpha_saturn_viewport_hud_stats(s,&produced,&matched,out.roles);
 if(width==512&&(flags&4u)){
  check(produced>=11&&matched>=11,"original HUD packets matched their semantic producers");
  for(unsigned n=1;n<10;++n)check(out.roles[n]>0,"every requested HUD component rendered");
 }else check(!produced&&!matched,"normal or disabled policy does not tag HUD packets");
 return out;
}
static void release(scene *a){alpha_saturn_canvas_destroy(a->canvas);alpha_saturn_viewport_detach(a->s);free(a->s);free(a->pixels);}
static void same_guest(const scene *a,const scene *b){
 check(!memcmp(a->s->wram_h,b->s->wram_h,sizeof(a->s->wram_h)),"all high RAM and original descriptors exact");
 check(!memcmp(a->s->wram_l,b->s->wram_l,sizeof(a->s->wram_l)),"all low RAM exact");
 check(!memcmp(a->s->vdp1_vram,b->s->vdp1_vram,sizeof(a->s->vdp1_vram)),"all original VDP1 commands and textures exact");
 check(!memcmp(a->s->vdp1_fb,b->s->vdp1_fb,sizeof(a->s->vdp1_fb))&&
       !memcmp(a->s->vdp1_meshfb,b->s->vdp1_meshfb,sizeof(a->s->vdp1_meshfb)),"hardware colour and mesh buffers exact");
 check(!memcmp(a->s->master.r,b->s->master.r,sizeof(a->s->master.r))&&a->s->master.pc==b->s->master.pc&&
       a->s->master.sr==b->s->master.sr&&a->s->master.cycles==b->s->master.cycles,"CPU results and clocks exact");
}
static void portraits(const scene *before,const scene *after,unsigned hardware){
 unsigned checked=0,nonblack=0;uint8_t guard[32]={0};
 for(unsigned n=0;n<after->packets;++n){
  const uint8_t *cmd=after->s->vdp1_vram+n*32u;unsigned role=alpha_saturn_viewport_hud_role(after->s,cmd);
  if(role!=ALPHA_HUD_PORTRAIT_LEFT&&role!=ALPHA_HUD_PORTRAIT_RIGHT)continue;
  memcpy(guard,cmd,32);
  unsigned size=word(cmd+10),w=((size>>8)&63u)*8u,h=size&255u,chr=word(cmd+8)*8u;
  unsigned flip=(word(cmd)>>4)&3u;int x=(short)word(cmd+12)+(512-(int)hardware)/2,y=(short)word(cmd+14);
  int delta=role==ALPHA_HUD_PORTRAIT_LEFT?-80:80;
  check(w==48&&h==21&&(role==ALPHA_HUD_PORTRAIT_LEFT?x+delta==0:x+delta+(int)w==512),"original portrait sprite reaches its screen edge");
  for(unsigned py=0;py<h;++py)for(unsigned px=0;px<w;++px){
   unsigned tx=(flip&1u)?w-1u-px:px,ty=(flip&2u)?h-1u-py:py;
   uint8_t byte=after->s->vdp1_vram[(chr+(ty*w+tx)/2u)&(VDP1_VRAM_SZ-1u)];
   unsigned index=(byte>>(tx&1u?0:4))&15u;if(!index)continue;
   check(before->pixels[(y+(int)py)*512u+x+px]==after->pixels[(y+(int)py)*512u+x+delta+px],"every opaque portrait texel retains its displayed colour and shape");
   nonblack+=(before->pixels[(y+(int)py)*512u+x+px]&0xffffffu)!=0;
   ++portrait_pixels;
  }
  ++checked;
 }
 check(checked==2,"both original portrait sprites inspected");
 check(nonblack>128,"portrait colour comparison uses visible artwork");
 guard[2]^=0x50;guard[3]^=0x14;
 check(alpha_saturn_viewport_hud_role(after->s,guard)!=0,"list links do not change semantic packet identity");
 guard[8]^=1;
 check(alpha_saturn_viewport_hud_role(after->s,guard)==0,"unregistered texture packet is not classified as a portrait");
 guard[8]^=1;uint64_t frame=after->s->frames;after->s->frames+=9;
 check(alpha_saturn_viewport_hud_role(after->s,guard)==0,"stale HUD packet cannot affect a later scene");
 after->s->frames=frame;check(alpha_saturn_viewport_width(after->s,384),"disable native-wide HUD");
 check(alpha_saturn_viewport_hud_role(after->s,guard)==0,"4:3 rejects all native-wide HUD tags");
}
int main(int argc,char **argv){
 if(argc!=2)return 1;
 FILE *file=fopen(argv[1],"rb");saturn *fixture=malloc(sizeof(*fixture));
 if(!file||!fixture||fread(fixture,1,sizeof(*fixture),file)!=sizeof(*fixture))return 1;
 fclose(file);const unsigned life_values[]={0,25,62,100,125};
 for(unsigned hardware=320;hardware<=352;hardware+=32){
  scene a=draw(fixture,hardware,384,1,125),b=draw(fixture,hardware,384,7,125);
  same_guest(&a,&b);check(!memcmp(a.pixels,b.pixels,384u*224u*4u),"all normal-mode pixels exact");release(&a);release(&b);
  for(unsigned value=0;value<5;++value){
   a=draw(fixture,hardware,512,1,life_values[value]);b=draw(fixture,hardware,512,7,life_values[value]);same_guest(&a,&b);
   for(unsigned y=40;y<224;++y)check(!memcmp(a.pixels+y*512u,b.pixels+y*512u,512u*4u),"every pixel outside the health HUD exact");
   for(unsigned y=12;y<36;++y)check(!memcmp(a.pixels+y*512u+240,b.pixels+y*512u+240,32u*4u),"connected central KO/timer pixels exact");
   portraits(&a,&b,hardware);++cases;release(&a);release(&b);
  }
 }
 printf("{\"passed\":true,\"checks\":%u,\"health_cases\":%u,\"opaque_portrait_pixels_compared\":%u,\"normal_mode_exact\":true,\"original_commands_and_hardware_pixels_exact\":true,\"central_ko_timer_pixels_exact\":true,\"world_pixels_exact\":true,\"packet_identity_age_and_mode_guards_passed\":true}\n",checks,cases,portrait_pixels);
 free(fixture);return 0;
}
