/* Ordered host-owned VDP1 layers. Returning zero from enqueue retains every
 * original hardware pixel, draw counter, completion time and guest readback. */
#include "canvas.h"
#include "canvas_composite.h"
#include "viewport.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
struct alpha_saturn_canvas {
 saturn *machine;
 uint8_t frame[2][VDP1_FB_SZ],mesh[2][VDP1_FB_SZ];
 uint64_t operations[5];int unsupported;
 unsigned width;uint64_t owner_key;saturn *shadow;
};
static uint64_t next_owner_key;
static void geometry(const alpha_saturn_canvas *c,int *w,int *h,int *x,int *y){
 vdp2_display_size(c->machine,w,h);*x=*y=0;
 if(c->width){*x=((int)c->width-*w)/2;*y=(224-*h)/2;*w=(int)c->width;*h=224;}
}
static void clip_axis(int32_t *lo,int32_t *hi,int origin,int source,int target){
 if(*lo<=0 && *hi>=source-1){*lo=0;*hi=target-1;}
 else{*lo+=origin;*hi+=origin;}
}
static saturn_vk_vdp1_op transform(const alpha_saturn_canvas *c,const saturn_vk_vdp1_op *input){
 saturn_vk_vdp1_op op=*input;if(!c->width)return op;
 int w,h,x,y,sw,sh;geometry(c,&w,&h,&x,&y);vdp2_display_size(c->machine,&sw,&sh);
 for(unsigned n=0;n<8;n+=2){op.xy[n]+=x;op.xy[n+1]+=y;}
 op.sys_x1=input->sys_x1>=sw-1?w-1:input->sys_x1+x;
 op.sys_y1=input->sys_y1>=sh-1?h-1:input->sys_y1+y;
 clip_axis(&op.usr_x0,&op.usr_x1,x,sw,w);clip_axis(&op.usr_y0,&op.usr_y1,y,sh,h);
 /* A full-width flat rectangle is a fill, with no artwork to resample. */
 if(op.kind==SATURN_VK_VDP1_QUAD && !op.textured && !(op.pmod&4u)){
  int lo=input->xy[0],hi=lo,rect=1;
  for(unsigned n=2;n<8;n+=2){if(input->xy[n]<lo)lo=input->xy[n];if(input->xy[n]>hi)hi=input->xy[n];}
  for(unsigned n=0;n<8;n+=2)if(input->xy[n]!=lo && input->xy[n]!=hi)rect=0;
  if(input->xy[1]!=input->xy[3] || input->xy[5]!=input->xy[7] || input->xy[0]!=input->xy[6] || input->xy[2]!=input->xy[4])rect=0;
  if(rect && lo<=0 && hi>=sw-1)for(unsigned n=0;n<8;n+=2)op.xy[n]=input->xy[n]==lo?0:w-1;
 }
 return op;
}
static void reset(void *data){
 alpha_saturn_canvas *c=data;
 if(c->width){alpha_saturn_canvas_viewport(c,c->width);return;}
 memcpy(c->frame,c->machine->vdp1_fb,sizeof(c->frame));memcpy(c->mesh,c->machine->vdp1_meshfb,sizeof(c->mesh));
}
static int enqueue(void *data,const saturn_vk_vdp1_op *op){
 alpha_saturn_canvas *c=data;
 if(op->target>1 || op->kind<1 || op->kind>4){c->unsupported=1;return 0;}
 ++c->operations[op->kind];uint8_t *frame=c->frame[op->target],*mesh=c->mesh[op->target];
 if(op->kind==SATURN_VK_VDP1_QUAD || op->kind==SATURN_VK_VDP1_LINE){
  saturn_vk_vdp1_op adjusted=transform(c,op);
  unsigned role=0;
  if(op->kind==SATURN_VK_VDP1_QUAD){
   unsigned packet=c->machine->vdp1_copr&(VDP1_VRAM_SZ-1u);
   if(packet<=VDP1_VRAM_SZ-32u)role=alpha_saturn_viewport_hud_role(c->machine,c->machine->vdp1_vram+packet);
  }
  int treatment=alpha_hud_geometry_at_layout(role,&adjusted,c->width,alpha_saturn_viewport_max_meter(c->machine));
  if(treatment<0)c->unsupported=1;
  else if(treatment==2){
   if(!alpha_saturn_canvas_hud_raster(c->machine,frame,mesh,&adjusted,role))c->unsupported=1;
  }else alpha_saturn_canvas_raster(c->machine,frame,mesh,&adjusted);
 }else if(op->kind==SATURN_VK_VDP1_ERASE){
  const saturn *s=c->machine;
  if(s->vdp1_ew_x3<=s->vdp1_ew_x1 || s->vdp1_ew_y3<s->vdp1_ew_y1){
   memset(frame,0,VDP1_FB_SZ);memset(mesh,0,VDP1_FB_SZ);
  }else{
   int x0=op->xy[0],y0=op->xy[1],x1=op->xy[2],y1=op->xy[3];
   if(c->width){
    int w,h,x,y,sw,sh;geometry(c,&w,&h,&x,&y);vdp2_display_size(c->machine,&sw,&sh);
    if(x0<=0 && x1>=sw){x0=0;x1=w;}else{x0+=x;x1+=x;}
    if(y0<=0 && y1>=sh-1){y0=0;y1=h-1;}else{y0+=y;y1+=y;}
   }
   for(int y=y0;y<=y1;++y)for(int x=x0;x<x1;++x){
    if((unsigned)x>=512u || (unsigned)y>=256u)continue;
    unsigned at=((unsigned)y*512u+(unsigned)x)*2u;
    frame[at]=op->flat>>8;frame[at+1]=op->flat;mesh[at]=mesh[at+1]=0;
   }
  }
 }else{
  if(op->tw!=1 && op->tw!=2 && op->tw!=4){c->unsupported=1;return 0;}
  for(unsigned n=0;n<op->tw;++n){
   unsigned at=(op->chr+n)&(VDP1_FB_SZ-1u);
   if(c->width){
    int w,h,x,y;geometry(c,&w,&h,&x,&y);x+=(int)((at/2u)%512u);y+=(int)(at/1024u);
    if((unsigned)x>=(unsigned)w || (unsigned)y>=(unsigned)h)continue;
    at=((unsigned)y*512u+(unsigned)x)*2u+(at&1u);
   }
   frame[at]=(uint8_t)(op->flat>>(8u*(op->tw-1u-n)));
   mesh[at&~1u]=mesh[(at&~1u)+1u]=0;
  }
 }
 return 0;
}
alpha_saturn_canvas *alpha_saturn_canvas_create(saturn *s){
 if(!s)return NULL;
 alpha_saturn_canvas *c=calloc(1,sizeof(*c));if(!c)return NULL;
 c->shadow=malloc(sizeof(*c->shadow));if(!c->shadow){free(c);return NULL;}
 c->owner_key=++next_owner_key;
 c->machine=s;memcpy(c->frame,s->vdp1_fb,sizeof(c->frame));memcpy(c->mesh,s->vdp1_meshfb,sizeof(c->mesh));return c;
}
void alpha_saturn_canvas_destroy(alpha_saturn_canvas *c){if(c){free(c->shadow);free(c);}}
void alpha_saturn_canvas_bind(alpha_saturn_canvas *c){
 if(c){saturn_vdp1_gpu_sink sink={c,enqueue,reset};vdp1_gpu_bind(c->machine,&sink);}
}
void alpha_saturn_canvas_unbind(alpha_saturn_canvas *c){if(c)vdp1_gpu_bind(c->machine,NULL);}
int alpha_saturn_canvas_matches(const alpha_saturn_canvas *c,char *error,size_t size){
 if(!c || c->unsupported){if(error&&size)snprintf(error,size,"Unsupported Saturn presentation operation");return 0;}
 for(unsigned target=0;target<2;++target)for(unsigned kind=0;kind<2;++kind){
  const uint8_t *actual=kind?c->mesh[target]:c->frame[target];
  const uint8_t *expected=kind?c->machine->vdp1_meshfb[target]:c->machine->vdp1_fb[target];
  if(memcmp(actual,expected,VDP1_FB_SZ)){
   unsigned at=0;while(at<VDP1_FB_SZ && actual[at]==expected[at])++at;
   if(error&&size)snprintf(error,size,"Saturn presentation %s buffer %u differs at byte %u (%02X/%02X)",kind?"mesh":"colour",target,at,actual[at],expected[at]);
   return 0;
  }
 }
 return 1;
}
int alpha_saturn_canvas_viewport(alpha_saturn_canvas *c,unsigned width){
 if(!c || (width && width!=384 && width!=512))return 0;
 c->width=width;
 if(!width){reset(c);return 1;}
 memset(c->frame,0,sizeof(c->frame));memset(c->mesh,0,sizeof(c->mesh));
 int w,h,x,y,sw,sh;geometry(c,&w,&h,&x,&y);vdp2_display_size(c->machine,&sw,&sh);
 if(sw<1||sw>512||sh<1||sh>256)return 0;
 for(unsigned target=0;target<2;++target)for(int sy=0;sy<sh;++sy)for(int sx=0;sx<sw;++sx){
  int dx=sx+x,dy=sy+y;if((unsigned)dx>=(unsigned)w || (unsigned)dy>=(unsigned)h)continue;
  unsigned from=((unsigned)sy*512u+(unsigned)sx)*2u,to=((unsigned)dy*512u+(unsigned)dx)*2u;
  memcpy(c->frame[target]+to,c->machine->vdp1_fb[target]+from,2);
  memcpy(c->mesh[target]+to,c->machine->vdp1_meshfb[target]+from,2);
 }
 return 1;
}
int alpha_saturn_canvas_frame(alpha_saturn_canvas *c,uint32_t *out,size_t count,int *width,int *height){
 if(!c || !out || !width || !height || c->unsupported)return 0;
 int w,h,x,y;geometry(c,&w,&h,&x,&y);
 int sw,sh;vdp2_display_size(c->machine,&sw,&sh);
 if(sw<1||sw>512||sh<1||sh>256)return 0;
 if(w<1||w>512||h<1||h>256||count<(size_t)w*h)return 0;
 memcpy(c->shadow,c->machine,sizeof(*c->shadow));
 memcpy(c->shadow->vdp1_fb,c->frame,sizeof(c->frame));memcpy(c->shadow->vdp1_meshfb,c->mesh,sizeof(c->mesh));
 c->shadow->vdp1_show_interp=0;c->shadow->vdp1_interp_ready=0;
 alpha_saturn_canvas_composite(c->shadow,out,w,h,0,x,y,c->owner_key);
 *width=w;*height=h;return 1;
}
