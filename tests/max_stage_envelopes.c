/* All original stage maps, every camera coordinate. Complete scene replays
   remain a separate check, including picture and animated maps. */
#include "../cache/max/native_layout/stage_tiles.c"
#include <stdio.h>
int rt_widescreen=1;
void f_089E0EA4(Cpu *c){(void)c;}
void f_0880A3C4(Cpu *c){c->r[2]=5;}
void f_089E1618(Cpu *c){(void)c;}
uint64_t rt_vblank_count(void){return 0;}
static unsigned checks;
#define CHECK(v) do{++checks;if(!(v)){fprintf(stderr,"Envelope failure %d: %s\n",__LINE__,#v);exit(1);}}while(0)
static unsigned load(const char *path,void *out,unsigned max){FILE*f=fopen(path,"rb");CHECK(f);unsigned n=fread(out,1,max,f);CHECK(!ferror(f));fclose(f);return n;}
int main(int argc,char **argv){
 CHECK(argc==3);CHECK(!psp_mem_init());CHECK(load(argv[1],guest_ptr(0x08804000u),2969492)==2969492);
 const gaddr record=0x09001000u,map=0x09010000u,layer=0x09008000u;
 unsigned cases=0,active=0,cyclic=0,special=0;puts("{\"stages\":[");
 for(unsigned choice=0;choice<38;++choice){
  int stage=*B(0x08A2B3E6u+choice),plane=0,min_depth=100;
  for(int n=0;n<3;++n){unsigned col=*B(0x08A09310u+stage*3+n);int depth=S16(0x08A03B10u+(col*2+1)*2);if(depth<min_depth){min_depth=depth;plane=n;}}
  if(stage==0x0a||stage==0x1e||stage==0x15||stage==0x20){++special;printf("%s{\"stage\":%d,\"geometry_check\":\"special_scene_replay_required\"}",choice?",\n":"",stage);continue;}
  char path[2048];snprintf(path,sizeof path,"%s/st%02x.pac",argv[2],stage);
  unsigned char data[131072];unsigned n=load(path,data,sizeof data),entry_size=0,entries;CHECK(n>=0x800);memcpy(&entries,data,4);CHECK(entries&&entries<64);
  unsigned at=0x800;
  for(unsigned e=0;e<entries;++e){unsigned type,size;memcpy(&type,data+8+e*8,4);memcpy(&size,data+12+e*8,4);CHECK(at+size<=n);if(!type){entry_size=size;break;}at+=(size+2047)&~2047u;}
  int size=plane==2?32:16;if(plane==0&&(stage==0x0f||stage==0x1c))size=32;if(plane==2&&(stage==1||stage==3||stage==0x0b))size=16;
  unsigned offset=plane*0x2000,map_bytes=(512/size)*(1024/size)*4;CHECK(entry_size>=offset+map_bytes);memset(guest_ptr(map),0,0x2000);memcpy(guest_ptr(map),data+at+offset,map_bytes);
  const Grid*g=size==16?&GRID_B268:&GRID_AB28;int cols=1024/size;
  int rate=stage_plane_rate(stage,plane),start=S16(0x08A08FC8u+stage*8+plane*2),previous=-10000,window=0,lo=1024,hi=0;
  if(plane==1)start=448;
  for(int row=0;row<512/size;++row)for(int col=0;col<cols;++col)if(*W(map+(row*cols+col)*4)&0x80000000u){if(lo>col*size)lo=col*size;if(hi<(col+1)*size)hi=(col+1)*size;}
  int ml=alpha_max_stage_envelopes[stage][plane][0],mr=alpha_max_stage_envelopes[stage][plane][1];if(mr>ml){if(lo<ml)lo=ml;if(hi>mr)hi=mr;}
  for(int camera=256;camera<=640;++camera){
   /* Match the actual background caller's fitted presentation offset. The
      game camera and original layer scroll above remain untouched. */
   SET16(FIGHT,stage);
   int delta=rate*(camera-448),h=(start+(delta>=0?delta/16:-((-delta+15)/16)))&1023,shift=stage_background_shift(camera,256,640),col=h/size;
   *W(0x092E8810u+(uint32_t)plane*0xA0)=(uint32_t)(delta*4096)&65535u;
   memset(guest_ptr(record),0,160);*W(record+GRID_MAP)=map;*W(record+GRID_BASE)=map;*W(record+GRID_LINE)=map+col*4;*W(record+GRID_LAYER)=layer;
   SET16(FIGHT,stage);SET16(GAME,1);SET16(GAME+2,2);SET16(GAME+4,3);*W(0x08AD8FECu)=0x088233ECu;
   SET16(0x092E88C2u,camera);SET16(0x092E88E4u,256);SET16(0x092E88E6u,640);SET16(0x092E88AAu,448);*W(SCALE_X)=0x3f800000u;*W(SCALE_Y)=0x3f800000u;
   SET16(record+GRID_KIND,0x70+plane*0x30+stage);SET16(record+GRID_DEPTH,2);*B(layer+122)=2;
   SET16(record+GRID_COL_BACK,cols);SET16(record+GRID_LINE_STEP,cols);SET16(record+GRID_MAP_COL,col);SET16(record+GRID_X0,-(h%size));SET16(record+GRID_COLS_TO_WRAP,cols-col);SET16(record+GRID_OFS_X,shift);
   unsigned char before[160];memcpy(before,guest_ptr(record),160);int motion=stage_motion_begin(record,g);StageFraming view=stage_frame_begin(record,g);
   if(view.active){int source=S16(record+GRID_MAP_COL)*size-S16(record+GRID_X0)-S16(record+GRID_OFS_X)-64;
    CHECK(view.width==hi-lo);
    const int sky_travel=stage==0x0c?80:stage==0x0f?96:0;
    const int native_source=source-sky_travel*(camera-256)/384;
    if(view.width>=512){
     CHECK(native_source>=lo&&native_source+512<=hi);
    }else{
     CHECK(lo-native_source==(513-view.width)/2);
     CHECK(native_source+512-hi==(512-view.width)/2);
    }
    if(source<previous)fprintf(stderr,"stage=%d plane=%d camera=%d rate=%d start=%d h=%d source=%d previous=%d\n",stage,plane,camera,rate,start,h,source,previous);
    CHECK(source>=previous);if(camera>256)CHECK(source-previous<=2);
    previous=source;window=view.width<512?view.width:512;++active;stage_frame_end(record,view);
   }else{CHECK(stage>=0x25&&stage<=0x28);++cyclic;}
   SET16(record+GRID_OFS_X,motion);CHECK(!memcmp(before,guest_ptr(record),160));
   rt_widescreen=0;CHECK(!stage_frame_begin(record,g).active);CHECK(!memcmp(before,guest_ptr(record),160));rt_widescreen=1;
   *H(0x08A03B10u+(2*2+1)*2)=9;CHECK(!stage_frame_begin(record,g).active);*H(0x08A03B10u+(2*2+1)*2)=5;++cases;
  }
  printf("%s{\"stage\":%d,\"plane\":%d,\"safe_edges\":[%d,%d],\"window\":%d,\"camera_cases\":385}",choice?",\n":"",stage,plane,lo,hi,window);
 }
 printf("\n],\"passed\":true,\"checks\":%u,\"camera_cases\":%u,\"fitted_cases\":%u,\"cyclic_cases\":%u,\"special_stages_requiring_scene_replay\":%u,\"original_4_3_and_guest_state_unchanged\":true,\"windows_gpu_execution\":false}\n",checks,cases,active,cyclic,special);psp_mem_free();return 0;
}
