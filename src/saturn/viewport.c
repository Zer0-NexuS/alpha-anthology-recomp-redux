/* Narrow native replacements of validated horizontal comparisons. The
 * original instruction still sets T first; disabled/unverified policy never
 * changes an instruction, operand register, tile step, PC or clock count. */
#include "viewport.h"
#include "retail_stage_view.h"
#include <stdlib.h>
#include <string.h>
typedef struct {uint32_t pc;uint16_t word;unsigned n,m,right;uint32_t block;uint64_t hash;int32_t bound;} alpha_cull_site;
#include "viewport_sites.inc"
#include "player_bounds.inc"
#include "meter_layout.inc"
#include "camera_layout.inc"
_Static_assert(sizeof(alpha_cull_sites)/sizeof(alpha_cull_sites[0])==ALPHA_SATURN_VIEWPORT_SITE_COUNT,"Culling site count mismatch");
typedef struct {uint32_t descriptor,stack;int original,shifted;} meter_scope;
typedef struct {uint32_t descriptor,stack,start;unsigned role;} hud_scope;
typedef struct {uint8_t packet[32];uint64_t hash,frame;unsigned role;} hud_tag;
typedef struct context {
 saturn *machine;alpha_saturn_viewport_status status;unsigned validated;meter_scope meter[2];
 hud_scope hud[2];hud_tag tags[128];unsigned tag_cursor;
 uint64_t hud_produced,hud_matched,hud_roles[10];struct context *next;
 int max_meter;
 uint64_t camera_adjusted[2];
} context;
static context *contexts;
static context *find(const saturn *s){for(context *c=contexts;c;c=c->next)if(c->machine==s)return c;return NULL;}
int alpha_saturn_viewport_width(saturn *s,unsigned width){
 if(!s || (width!=384 && width!=512))return 0;
 context *c=find(s);
 if(!c){c=calloc(1,sizeof(*c));if(!c)return 0;c->machine=s;c->next=contexts;contexts=c;}
 c->status.width=width;return 1;
}
int alpha_saturn_viewport_features(saturn *s,unsigned flags){
 context *c=find(s);if(!c || flags&~(ALPHA_SATURN_VIEWPORT_CULLING|ALPHA_SATURN_VIEWPORT_PLAYER_BOUNDS|ALPHA_SATURN_VIEWPORT_METERS))return 0;
 /* A format change keeps the same original command producers. Retain their
  * identities while the display banks catch up with the requested width. */
 if(c->status.features==flags)return 1;
 unsigned width=c->status.width;memset(&c->status,0,sizeof(c->status));c->status.width=width;c->status.features=flags;c->validated=0;
 memset(c->hud,0,sizeof(c->hud));memset(c->tags,0,sizeof(c->tags));c->tag_cursor=0;
 c->hud_produced=c->hud_matched=0;memset(c->hud_roles,0,sizeof(c->hud_roles));return 1;
}
void alpha_saturn_viewport_detach(saturn *s){
 context **p=&contexts;while(*p){context *c=*p;if(c->machine==s){*p=c->next;free(c);return;}p=&c->next;}
}
void alpha_saturn_viewport_status_get(const saturn *s,alpha_saturn_viewport_status *out){
 if(!out)return;
 context *c=find(s);memset(out,0,sizeof(*out));if(c)*out=c->status;
}
static void fault(context *c,uint32_t pc,int32_t bound){if(!c->status.fault){c->status.fault=1;c->status.fault_pc=pc;c->status.fault_bound=bound;}}
void alpha_saturn_viewport_compare(sh2 *cpu,uint32_t pc,uint16_t word){
 context *c=find(cpu->sys);if(!c || !(c->status.features&ALPHA_SATURN_VIEWPORT_CULLING))return;
 uint32_t physical=pc&0x07ffffffu;
 for(unsigned i=0;i<ALPHA_SATURN_VIEWPORT_SITE_COUNT;++i){
  const alpha_cull_site *site=&alpha_cull_sites[i];if(physical!=site->pc || word!=site->word)continue;
  ++c->status.hits[i];int32_t bound=(int32_t)cpu->r[site->m];
  if(bound!=site->bound){fault(c,physical,bound);return;}
  unsigned group=i/2;
  if(!(c->validated&(1u<<group))){
   uint64_t hash=UINT64_C(14695981039346656037);
   const uint8_t *code=cpu->sys->wram_h+(site->block-0x06000000u);
   for(unsigned n=0;n<64;++n)hash=(hash^code[n])*UINT64_C(1099511628211);
   if(hash!=site->hash){fault(c,physical,bound);return;}c->validated|=1u<<group;
  }
  int sw,sh;vdp2_display_size(cpu->sys,&sw,&sh);(void)sh;
  if(sw!=320 && sw!=352){fault(c,physical,sw);return;}
  int origin=((int)c->status.width-sw)/2;
  int32_t limit=site->right?sw+origin:bound-origin;
  unsigned result=(int32_t)cpu->r[site->n]>=limit;
  cpu->sr=(cpu->sr&~1u)|result;++c->status.adjusted[i];return;
 }
 fault(c,physical,0);
}
static uint32_t high32(const saturn *s,uint32_t a){
 const uint8_t *p=s->wram_h+(a-0x06000000u);return (uint32_t)p[0]<<24|(uint32_t)p[1]<<16|(uint32_t)p[2]<<8|p[3];
}
static int32_t high16(const saturn *s,uint32_t a){
 const uint8_t *p=s->wram_h+(a-0x06000000u);return (int16_t)((unsigned)p[0]<<8|p[1]);
}
static uint32_t world_camera(const saturn *s){
 return high32(s,ALPHA_PLAYER_CAMERA_TABLE+2u*4u)&0x07ffffffu;
}
static int world_camera_valid(uint32_t camera){
 return camera>=0x06000000u&&camera<=0x060fff80u;
}
void alpha_saturn_viewport_prepare_field(saturn *s){
 const context *c=find(s);
 if(!c||c->status.width!=512u||!(c->status.features&ALPHA_SATURN_VIEWPORT_PLAYER_BOUNDS))return;
 const uint32_t camera=world_camera(s);
 if(!world_camera_valid(camera))return;
 const int minimum=high16(s,camera+0x44u),maximum=high16(s,camera+0x46u);
 const int initial=(minimum+maximum)/2;
 if(minimum!=256||maximum!=640||high16(s,camera+0x10u)!=initial||
    high16(s,camera+0x20u)!=initial)return;
 const alpha_saturn_stage_view *view=alpha_saturn_retail_stage(s,c->status.width);
 if(!view||(initial>=view->first&&initial<=view->last))return;
 int width,height;vdp2_display_size(s,&width,&height);
 if(width!=352)return;
 // Seed the stock round-start camera inside the measured widescreen range.
 // The next retail field updates every parallax plane from this camera.
 const uint16_t start=(uint16_t)((view->first+view->last)/2);
 bus_w16(s,camera+0x10u,start);
 bus_w16(s,camera+0x20u,start);
}
unsigned alpha_saturn_original_camera_span(const saturn *s){
 const uint32_t camera=world_camera(s);
 if(!world_camera_valid(camera))return 0;
 const int span=high16(s,camera+0x46u)-high16(s,camera+0x44u);
 return span>0?(unsigned)span:0;
}
void alpha_saturn_viewport_camera_stats(const saturn *s,uint64_t adjusted[2]){
 const context *c=find(s);for(unsigned n=0;n<2;++n)adjusted[n]=c?c->camera_adjusted[n]:0;
}
void alpha_saturn_viewport_camera(sh2 *cpu,uint32_t pc,uint16_t word){
 context *c=find(cpu->sys);
 if(!c||c->status.width!=512u||!(c->status.features&ALPHA_SATURN_VIEWPORT_PLAYER_BOUNDS))return;
 const unsigned physical=pc&0x07ffffffu;unsigned side;
 if(physical==ALPHA_CAMERA_MAX_PC&&word==ALPHA_CAMERA_BOUND_WORD)side=0;
 else if(physical==ALPHA_CAMERA_MIN_PC&&word==ALPHA_CAMERA_BOUND_WORD)side=1;
 else {fault(c,physical,word);return;}
 saturn *s=cpu->sys;
 const uint32_t camera=world_camera(s);
 // This original routine also services parallax objects. Only the main
 // world camera's clamps change; its ordinary updates drive the other layers.
 if((cpu->r[4]&0x07ffffffu)!=camera)return;
 if(!world_camera_valid(camera)){fault(c,physical,(int32_t)camera);return;}
 uint64_t hash=UINT64_C(14695981039346656037);
 unsigned base=side?ALPHA_CAMERA_MIN_CONTEXT:ALPHA_CAMERA_MAX_CONTEXT;
 for(unsigned n=0;n<64;++n)hash=(hash^s->wram_h[base-0x06000000u+n])*UINT64_C(1099511628211);
 if(hash!=(side?ALPHA_CAMERA_MIN_HASH:ALPHA_CAMERA_MAX_HASH)){fault(c,physical,0);return;}
 int minimum=high16(s,camera+0x44u),maximum=high16(s,camera+0x46u);
 const unsigned offset=side?0x44u:0x46u;
 if(cpu->r[0]!=offset||(int32_t)cpu->r[6]!=(side?minimum:maximum)||minimum>maximum){fault(c,physical,(int32_t)cpu->r[6]);return;}
 // Compare with the original hardware viewport, not the host's padded
 // 384-wide canvas. Retail battle output is 352 pixels; using a 64-pixel
 // margin exposed 16 pixels of unauthored stage padding at either end.
 int sourceWidth,sourceHeight;vdp2_display_size(s,&sourceWidth,&sourceHeight);
 if(sourceWidth<=0||sourceWidth>512){fault(c,physical,sourceWidth);return;}
 int left,right;
 alpha_saturn_retail_camera(s,c->status.width,sourceWidth,minimum,maximum,&left,&right);
 // Change only the register loaded by retail code; its camera/parallax
 // updates still run in their original order and use unchanged RAM bounds.
 cpu->r[6]=(uint32_t)(side?left:right);
 ++c->camera_adjusted[side];
}
void alpha_saturn_viewport_player(sh2 *cpu,uint32_t pc,uint16_t word){
 context *c=find(cpu->sys);if(!c || !(c->status.features&ALPHA_SATURN_VIEWPORT_PLAYER_BOUNDS))return;
 uint32_t physical=pc&0x07ffffffu;unsigned site;
 if(physical==ALPHA_PLAYER_DELTA_PC && word==ALPHA_PLAYER_DELTA_WORD)site=0;
 else if(physical==ALPHA_PLAYER_WIDTH_PC && word==ALPHA_PLAYER_WIDTH_WORD)site=1;
 else{fault(c,physical,word);return;}
 if((cpu->r[14]&0x07ffffffu)!=ALPHA_PLAYER_CURRENT){fault(c,physical,(int32_t)cpu->r[14]);return;}
 const saturn *s=cpu->sys;uint32_t player=high32(s,ALPHA_PLAYER_CURRENT)&0x07ffffffu;
 const unsigned width=c->status.width;
 if(player!=ALPHA_PLAYER_ONE && player!=ALPHA_PLAYER_TWO)return;
 ++c->status.player_hits[site];
 /* This code is a loaded overlay: recheck its context at each boundary site.
  * Four short checks per game tick avoid accepting a later overlay with the
  * same two opcode words but different surrounding code. */
 {
  uint64_t hash=UINT64_C(14695981039346656037);const uint8_t *code=s->wram_h+(ALPHA_PLAYER_CONTEXT-0x06000000u);
  for(unsigned i=0;i<64;++i)hash=(hash^code[i])*UINT64_C(1099511628211);
  if(hash!=ALPHA_PLAYER_CONTEXT_HASH){fault(c,physical,0);return;}
 }
 if(!site){
  unsigned selector=s->wram_h[player-0x06000000u+14];
  if(selector<1 || selector>3){fault(c,physical,(int32_t)selector);return;}
  uint32_t camera=high32(s,ALPHA_PLAYER_CAMERA_TABLE+selector*4u)&0x07ffffffu;
  if(camera<0x06000000u || camera>0x060fffe8u || (cpu->r[6]&0x07ffffffu)!=camera){fault(c,physical,(int32_t)camera);return;}
  unsigned margin=(uint16_t)high16(s,player+184);int32_t origin=high16(s,camera+16);
  uint32_t delta=(uint32_t)high16(s,player+16)-margin-(uint32_t)origin;
  if(cpu->r[5]!=margin || cpu->r[0]!=(uint32_t)origin || cpu->r[4]!=delta){fault(c,physical,(int32_t)cpu->r[4]);return;}
  // Keep the retail player delta and width together on the logical
  // 384-column field centered inside the 512-column presentation.
  // The separate camera, culling and meter hooks retain the wide viewport.
  if(width==512u)return;
 }else{
  if(cpu->r[2]!=384u){fault(c,physical,(int32_t)cpu->r[2]);return;}
  if(width==512u)return;
 }
 ++c->status.player_adjusted[site];
}
static void high_put16(saturn *s,uint32_t address,int value){
 uint8_t *p=s->wram_h+(address-0x06000000u);p[0]=(unsigned)value>>8;p[1]=(unsigned)value;
}
static uint64_t hud_hash(const uint8_t packet[32]){
 uint64_t hash=UINT64_C(14695981039346656037);
 /* The retail list finalizer changes NEXT to ASSIGN for the last drawable
  * packet. Link mode/address do not change its pixels; keep skip/end, all
  * texture/geometry bits and every other byte in the identity. */
 for(unsigned n=0;n<32;++n)if(n!=2&&n!=3)hash=(hash^(n?packet[n]:packet[n]&0xcfu))*UINT64_C(1099511628211);
 return hash;
}
unsigned alpha_saturn_viewport_hud_role(const saturn *s,const uint8_t packet[32]){
 context *c=find(s);
 if(!c||!(c->status.features&ALPHA_SATURN_VIEWPORT_METERS))return 0;
 uint64_t hash=hud_hash(packet);
 for(unsigned n=0;n<128;++n){
  const hud_tag *tag=&c->tags[(c->tag_cursor-1u-n)&127u];
  if(!tag->role||tag->hash!=hash||s->frames<tag->frame||s->frames-tag->frame>8u)continue;
  if((tag->packet[0]&0xcfu)==(packet[0]&0xcfu)&&tag->packet[1]==packet[1]&&!memcmp(tag->packet+4,packet+4,28)){
   if(c->status.width==384&&tag->role<ALPHA_HUD_SUPER_LEFT&&
      !(c->max_meter&&alpha_hud_life_role(tag->role)))return 0;
   ++c->hud_matched;if(tag->role<10)++c->hud_roles[tag->role];return tag->role;
  }
 }
 return 0;
}
void alpha_saturn_viewport_hud_stats(const saturn *s,uint64_t *produced,uint64_t *matched,uint64_t roles[10]){
 context *c=find(s);
 if(produced)*produced=c?c->hud_produced:0;
 if(matched)*matched=c?c->hud_matched:0;
 if(roles){if(c)memcpy(roles,c->hud_roles,sizeof(c->hud_roles));else memset(roles,0,10*sizeof(*roles));}
}
static unsigned hud_descriptor(uint32_t descriptor,uint32_t *root,unsigned *count,unsigned *index){
 static const unsigned char health[13]={ALPHA_HUD_PORTRAIT_LEFT,ALPHA_HUD_PORTRAIT_RIGHT,0,0,
  ALPHA_HUD_LIFE_LEFT,ALPHA_HUD_LIFE_LEFT,ALPHA_HUD_LIFE_RIGHT,ALPHA_HUD_LIFE_RIGHT,
  0,0,0,ALPHA_HUD_NAME_LEFT,ALPHA_HUD_NAME_RIGHT};
 static const unsigned char frame[25]={ALPHA_HUD_BACK_LEFT,ALPHA_HUD_BACK_RIGHT,ALPHA_HUD_FRAME};
 if(descriptor>=0x0607bc28u&&descriptor<0x0607bc28u+13u*24u){
  *root=0x0607bc20u;*count=13;*index=(descriptor-0x0607bc28u)/24u;
  return (descriptor-0x0607bc28u)%24u?0:health[*index];
 }
 if(descriptor>=0x0607c254u&&descriptor<0x0607c254u+25u*24u){
  *root=0x0607c24cu;*count=25;*index=(descriptor-0x0607c254u)/24u;
  return (descriptor-0x0607c254u)%24u?0:frame[*index];
 }
 return 0;
}
static int meter_context(context *c,const saturn *s,uint32_t physical){
 uint64_t hash=UINT64_C(14695981039346656037);const uint8_t *code=s->wram_h+(ALPHA_METER_CONTEXT-0x06000000u);
 for(unsigned n=0;n<128;++n)hash=(hash^code[n])*UINT64_C(1099511628211);
 if(hash!=ALPHA_METER_CONTEXT_HASH){fault(c,physical,0);return 0;}return 1;
}
int alpha_saturn_viewport_set_max_meter(saturn *s,int enabled){
 context *c=find(s);if(!c)return 0;
 c->max_meter=enabled!=0;return 1;
}
int alpha_saturn_viewport_max_meter(const saturn *s){
 const context *c=find(s);return c&&c->max_meter;
}
void alpha_saturn_viewport_meter(sh2 *cpu,uint32_t pc,uint16_t word){
 context *c=find(cpu->sys);if(!c)return;unsigned physical=pc&0x07ffffffu;
 meter_scope *scope=&c->meter[!!cpu->is_slave];saturn *s=cpu->sys;
 hud_scope *hud=&c->hud[!!cpu->is_slave];
 if(physical==ALPHA_METER_END_PC && word==ALPHA_METER_END_WORD){
  /* A pending scope must finish even if the user changed modes meanwhile. */
  if(scope->descriptor && ((cpu->r[14]-24u)&0x07ffffffu)==scope->descriptor && cpu->r[15]==scope->stack){
   if(high16(s,ALPHA_METER_ORIGIN_X)!=scope->shifted){fault(c,physical,high16(s,ALPHA_METER_ORIGIN_X));return;}
   high_put16(s,ALPHA_METER_ORIGIN_X,scope->original);memset(scope,0,sizeof(*scope));++c->status.meter_restored;
  }
  if(hud->descriptor&&((cpu->r[14]-24u)&0x07ffffffu)==hud->descriptor&&cpu->r[15]==hud->stack){
   unsigned end=(uint16_t)high16(s,0x060694fcu);
   if(end<hud->start||end>1024u||end-hud->start>16u){fault(c,physical,(int32_t)end);return;}
   for(unsigned n=hud->start;n<end;++n){
    hud_tag *tag=&c->tags[c->tag_cursor++&127u];
    memcpy(tag->packet,s->wram_h+0x69500u+n*32u,32);tag->hash=hud_hash(tag->packet);
    tag->frame=s->frames;tag->role=hud->role;++c->hud_produced;
   }
   memset(hud,0,sizeof(*hud));
  }
  return;
 }
 if(!(c->status.features&ALPHA_SATURN_VIEWPORT_METERS))return;
#ifndef ALPHA_SATURN_MEDNAFEN
 if(c->status.width==384)return;
#endif
 if(physical!=ALPHA_METER_BEGIN_PC || word!=ALPHA_METER_BEGIN_WORD){fault(c,physical,word);return;}
 uint32_t descriptor=cpu->r[14]&0x07ffffffu;
 uint32_t root=0;unsigned count=0,hud_index=0;unsigned role=hud_descriptor(descriptor,&root,&count,&hud_index);
 if(role&&(cpu->r[0]&255u)){
  if(hud->descriptor||high32(s,root+4)!=root+8u||high16(s,root+2)!=(int)count||
     cpu->r[13]!=count-hud_index||s->wram_h[descriptor-0x06000000u]>2u){fault(c,physical,(int32_t)descriptor);return;}
  if(!meter_context(c,s,physical))return;
  unsigned start=(uint16_t)high16(s,0x060694fcu);
  if(start>1024u){fault(c,physical,(int32_t)start);return;}
  hud->descriptor=descriptor;hud->stack=cpu->r[15];hud->start=start;hud->role=role;return;
 }
 if(descriptor<ALPHA_METER_BASE || descriptor>=ALPHA_METER_BASE+44u*24u || (descriptor-ALPHA_METER_BASE)%24u)return;
 unsigned index=(descriptor-ALPHA_METER_BASE)/24u;int owner=alpha_meter_owners[index];
 if(owner<0 || !(cpu->r[0]&255u))return;
 if(scope->descriptor){fault(c,physical,(int32_t)descriptor);return;}
 if(high32(s,ALPHA_METER_ROOT+4)!=ALPHA_METER_BASE || high16(s,ALPHA_METER_ROOT+2)!=44 ||
    cpu->r[13]!=44u-index || s->wram_h[descriptor-0x06000000u]>2u){fault(c,physical,(int32_t)descriptor);return;}
 if(!meter_context(c,s,physical))return;
#ifdef ALPHA_SATURN_MEDNAFEN
 // Direct WRAM writes do not update the CPU's cached drawing origin. Tag
 // the original draw packets and place the native copies at the GPU boundary.
 // The source packets and guest framebuffer coordinates stay unchanged.
 if(hud->descriptor){fault(c,physical,(int32_t)descriptor);return;}
 unsigned start=(uint16_t)high16(s,0x060694fcu);
 if(start>1024u){fault(c,physical,(int32_t)start);return;}
 hud->descriptor=descriptor;hud->stack=cpu->r[15];hud->start=start;
 hud->role=owner?ALPHA_HUD_SUPER_RIGHT:ALPHA_HUD_SUPER_LEFT;
 ++c->status.meter_components[owner];return;
#endif
 int sw,sh;vdp2_display_size(s,&sw,&sh);(void)sh;int original=high16(s,ALPHA_METER_ORIGIN_X);
 if((sw!=320 && sw!=352) || original!=-(384-sw)/2){fault(c,physical,original);return;}
 /* The retail outer frame starts eight logical pixels inside the 384-wide
  * canvas. Move that margin too, keeping every meter texel unscaled. */
 int delta=alpha_hud_power_meter_offset(c->status.width,c->max_meter)*(owner?1:-1);
 scope->descriptor=descriptor;scope->stack=cpu->r[15];scope->original=original;scope->shifted=original+delta;
 high_put16(s,ALPHA_METER_ORIGIN_X,scope->shifted);++c->status.meter_components[owner];
}
