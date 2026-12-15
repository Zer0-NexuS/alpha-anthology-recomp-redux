/* Direct data-drive adapter. It leaves the firmware handshake and audio
 * clock untouched, and never completes a request inside its command reply. */
#include "loading.h"
#include "disc.h"
#include "loading_policy.inc"
#include "scene_policy.inc"
#include <stdlib.h>
#include <string.h>
typedef struct context {saturn *machine;alpha_saturn_loading_status status;unsigned screen_call,closing,intro_checked,intro_seen,intro_active,intro_finished;uint32_t screen_stack;struct context *next;} context;
static context *contexts;
static context *find(const saturn *s){for(context *c=contexts;c;c=c->next)if(c->machine==s)return c;return NULL;}
void alpha_saturn_loading_frame_begin(saturn *s){context *c=find(s);if(c)c->intro_checked=c->intro_seen=0;}
void alpha_saturn_loading_scene_pc(sh2 *cpu,uint32_t pc){
 if(cpu->is_slave||(pc&0x07ffffffu)<ALPHA_INTRO_BASE||(pc&0x07ffffffu)>=ALPHA_INTRO_BASE+ALPHA_INTRO_BYTES)return;
 context *c=find(cpu->sys);if(!c||c->intro_checked)return;c->intro_checked=1;
 const uint8_t *bytes=cpu->sys->wram_h+(ALPHA_INTRO_BASE-0x06000000u);uint64_t hash=UINT64_C(14695981039346656037);
 for(unsigned i=0;i<ALPHA_INTRO_BYTES;++i){if((i>=114390u&&i<114392u)||(i>=114538u&&i<114540u))continue;hash=(hash^bytes[i])*UINT64_C(1099511628211);}
 c->intro_seen=hash==ALPHA_INTRO_HASH||hash==ALPHA_INTRO_ENGLISH_HASH;
}
int alpha_saturn_loading_raster_intro(const saturn *s){
 context *c=find(s);if(!c)return 1;
 /* The same resident module services a later title callback. Its verified
  * animation-active byte clears when the raster sequence completes; mere
  * execution in OPENING.Z must not apply the intro crop to those callbacks. */
 if(c->intro_seen&&s->wram_h[0x7b2ebu]==1u)c->intro_active=1;
 if(c->intro_active&&s->wram_h[0x7b2ebu]==0u){c->intro_active=0;c->intro_finished=1;}
 /* Classify the entire cold opener for its presentation crop, including its
  * resource handoffs. Task counters also change in ordinary game/menu work
  * and are not reliable scene identities. */
 return !c->intro_finished||c->intro_active;
}
int alpha_saturn_loading_enable(saturn *s,int enabled){
 if(!s)return 0;
 context *c=find(s);
 if(c && (c->screen_call || c->status.screen_active))return 0;
 if(!c){c=calloc(1,sizeof(*c));if(!c)return 0;c->machine=s;c->next=contexts;contexts=c;}
 memset(&c->status,0,sizeof(c->status));c->status.enabled=!!enabled;return 1;
}
int alpha_saturn_loading_hide(saturn *s,int enabled){
 context *c=find(s);if(!c || c->screen_call || c->status.screen_active)return 0;
 c->status.screen_enabled=!!enabled;return 1;
}
void alpha_saturn_loading_detach(saturn *s){
 context **p=&contexts;while(*p){context *c=*p;if(c->machine==s){*p=c->next;free(c);return;}p=&c->next;}
}
void alpha_saturn_loading_command(saturn *s,unsigned opcode){
 context *c=find(s);if(!c || !c->status.enabled)return;
 if(opcode!=0x10 && opcode!=0x74)return;
 c->status.active=0;
 if(opcode!=0x10 || (s->master.pr&0x07ffffffu)!=ALPHA_LOAD_CALLER)return;
 uint64_t hash=UINT64_C(14695981039346656037);
 const uint8_t *code=s->wram_h+(ALPHA_LOAD_CONTEXT-0x06000000u);
 for(unsigned i=0;i<ALPHA_LOAD_CONTEXT_BYTES;++i)hash=(hash^code[i])*UINT64_C(1099511628211);
 if(hash!=ALPHA_LOAD_CONTEXT_HASH){c->status.fault=1;return;}
 /* Streaming music is delivered as data sectors rather than CD-DA. Keep
  * its drive clock too. Only a bounded, known ISO resource can be sped up. */
 uint32_t start=((uint32_t)(s->cd.cmd_stage[0]&0x7fu)<<16)|s->cd.cmd_stage[1];
 uint32_t count=((uint32_t)(s->cd.cmd_stage[2]&0x7fu)<<16)|s->cd.cmd_stage[3];
 if(!(s->cd.cmd_stage[0]&0x80u) || start<150u || !count)return;
 uint32_t lba=start-150u;iso_fs *fs=s->cd.iso;int resource=0;
 if(fs)for(int i=0;i<fs->nentries;++i){
  const iso_entry *entry=&fs->entries[i];uint32_t sectors=(entry->size+2047u)/2048u;
  if(entry->is_dir || entry->readable!=1 || entry->in_audio || lba<entry->lba || lba-entry->lba>=sectors || count>sectors-(lba-entry->lba))continue;
  const char *ext=strrchr(entry->path,'.');
  resource=ext && strcmp(ext,".MUS") && strcmp(ext,".mus");break;
 }
 if(!resource)return;
 c->status.active=1;++c->status.requests;
}
unsigned alpha_saturn_loading_quota(saturn *s){
 context *c=find(s);
 if(!c || !c->status.enabled || !c->status.active || c->status.fault || s->cd.cdda_play)return 0;
 ++c->status.ticks;c->status.sectors_budgeted+=CD_PART_SECTORS;return CD_PART_SECTORS;
}
uint64_t alpha_saturn_loading_period(const saturn *s,uint64_t original){
 context *c=find(s);
 if(!c || !c->status.enabled || !c->status.active || c->status.fault || s->cd.cdda_play)return original;
 /* The direct resource provider need not wait for a physical subcode sector.
  * Keep a nonzero reply pickup window; command/response guards remain in the
  * original CD protocol, including its double-snapshot consistency check. */
 return original>4096u?4096u:original;
}
void alpha_saturn_loading_screen(sh2 *cpu,uint32_t pc,uint16_t word){
 context *c=find(cpu->sys);if(!c || !c->status.screen_enabled)return;
 uint32_t physical=pc&0x07ffffffu;
 if(cpu->is_slave || !((physical==ALPHA_LOAD_SCREEN_ENTRY && word==0x644cu) ||
     (physical==ALPHA_LOAD_SCREEN_RETURN && word==0x000bu))){c->status.fault=1;return;}
 uint64_t hash=UINT64_C(14695981039346656037);
 const uint8_t *code=cpu->sys->wram_h+(ALPHA_LOAD_SCREEN_ENTRY-0x06000000u);
 for(unsigned i=0;i<ALPHA_LOAD_SCREEN_BYTES;++i)hash=(hash^code[i])*UINT64_C(1099511628211);
 if(hash!=ALPHA_LOAD_SCREEN_HASH){c->status.fault=1;return;}
 if(physical==ALPHA_LOAD_SCREEN_ENTRY){
  if(c->screen_call){c->status.fault=1;return;}
  c->screen_call=1;c->screen_stack=cpu->r[15];c->closing=!(cpu->r[4]&255u);
  if(c->closing)++c->status.screen_hides;
  else{++c->status.screen_shows;c->status.screen_active=1;}
 }else{
  if(!c->screen_call || cpu->r[15]+4u!=c->screen_stack){c->status.fault=1;return;}
  if(c->closing)c->status.screen_active=0;
  c->screen_call=0;++c->status.screen_returns;
 }
}
void alpha_saturn_loading_hidden_field(saturn *s){context *c=find(s);if(c)++c->status.hidden_fields;}
void alpha_saturn_loading_status_get(const saturn *s,alpha_saturn_loading_status *out){
 if(!out)return;
 context *c=find(s);memset(out,0,sizeof(*out));if(c)*out=c->status;
}
