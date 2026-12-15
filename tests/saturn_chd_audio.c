/* Synthetic nonzero PCM verifies the CHD-to-disc ABI byte order and padding.
 * The retail disc's second track is silent at the sampled boundaries.
 */
#include "chd_disc.h"
#include <libchdr/chd.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static chd_header header;
static int reads,checks,mode;
static void check(int ok,const char *what){++checks;if(!ok){fprintf(stderr,"FAIL %s\n",what);exit(1);}}
chd_error chd_open(const char *p,int m,chd_file *parent,chd_file **out){
 (void)p;(void)m;(void)parent;*out=(chd_file *)&header;return CHDERR_NONE;
}
void chd_close(chd_file *f){(void)f;}
const chd_header *chd_get_header(chd_file *f){(void)f;return &header;}
const char *chd_error_string(chd_error e){(void)e;return "synthetic failure";}
chd_error chd_get_metadata(chd_file *f,uint32_t tag,uint32_t i,void *out,uint32_t n,uint32_t *len,uint32_t *rt,uint8_t *flags){
 (void)f;(void)tag;(void)len;(void)rt;(void)flags;
 if(i>=2)return CHDERR_METADATA_NOT_FOUND;
 const char *t=i==0?"TRACK:1 TYPE:MODE1_RAW SUBTYPE:NONE FRAMES:5 PREGAP:0 PGTYPE:MODE1 PGSUB:NONE POSTGAP:0":
                   "TRACK:2 TYPE:AUDIO SUBTYPE:NONE FRAMES:2 PREGAP:1 PGTYPE:VAUDIO PGSUB:NONE POSTGAP:0";
 if(mode==1 && i==1)t="TRACK:2 TYPE:AUDIO SUBTYPE:NONE FRAMES:2 PREGAP:1 PGTYPE:AUDIO PGSUB:NONE POSTGAP:0";
 snprintf(out,n,"%s",t);return CHDERR_NONE;
}
chd_error chd_read(chd_file *f,uint32_t hunk,void *out){
 (void)f;++reads;
 if(hunk>1)return CHDERR_READ_ERROR;
 unsigned char *b=out;memset(b,0,header.hunkbytes);
 for(unsigned i=0;i<header.hunkbytes;++i){
  unsigned absolute=hunk*header.hunkbytes+i,frame=absolute/2448,local=absolute%2448;
  if(frame<5){if(local>0 && local<11)b[i]=255;else if(local==15)b[i]=1;else if(local>=16 && local<2064)b[i]=(unsigned char)(0x10+frame);}
  else if(frame==8 || frame==9){static const unsigned char pcm[]={0x12,0x34,0xab,0xcd};b[i]=pcm[local%4];}
 }
 return CHDERR_NONE;
}
int main(void){
 header.unitbytes=2448;header.hunkbytes=19584;header.logicalbytes=12*2448;
 disc d={0};unsigned char raw[2352],data[2048];track_mode type;
 check(alpha_saturn_chd_open(&d,"fixture")==0,"open stored-pregap layout");
 check(d.total_sectors==7 && d.tracks[1].start_lba==6,"stored pregap included once");
 check(alpha_saturn_chd_sector(&d,0,data,&type)==0 && type==TRACK_MODE1 && data[0]==0x10 && data[2047]==0x10,"MODE1 payload offset");
 check(alpha_saturn_chd_sector(&d,4,data,&type)==0 && data[0]==0x14,"last data sector before CHD padding");
 check(alpha_saturn_chd_raw(&d,5,raw)==0,"audio pregap begins at padded stored frame eight");
 check(raw[0]==0x34 && raw[1]==0x12 && raw[2]==0xcd && raw[3]==0xab,"nonzero stereo PCM endian conversion");
 check(raw[2348]==0x34 && raw[2351]==0xab,"entire audio sector converted");
 check(alpha_saturn_chd_raw(&d,6,raw)==0 && reads==2,"adjacent sectors share bounded hunk cache");
 check(alpha_saturn_chd_sector(&d,6,data,&type)==-2 && type==TRACK_AUDIO,"audio never treated as ISO data");
 check(alpha_saturn_chd_raw(&d,7,raw)==-1,"physical leadout excludes padding");
 alpha_saturn_chd_close(&d);
 check(d.chd_context==NULL,"close releases adapter state");
 memset(&d,0,sizeof(d));mode=1;
 check(alpha_saturn_chd_open(&d,"fixture")==0,"open virtual-pregap layout");
 check(d.total_sectors==8 && d.tracks[1].start_lba==6,"virtual pregap extends physical span");
 memset(raw,255,sizeof(raw));check(alpha_saturn_chd_raw(&d,5,raw)==0,"read virtual pregap");
 int zero=1;for(unsigned i=0;i<2352;++i)zero&=raw[i]==0;
 check(zero,"virtual pregap synthesized as silence");
 check(alpha_saturn_chd_raw(&d,6,raw)==0 && raw[0]==0x34 && raw[3]==0xab,"virtual gap does not shift stored PCM");
 alpha_saturn_chd_close(&d);
 printf("{\"checks\":%d,\"passed\":true,\"nonzero_stereo_pcm\":true}\n",checks);
 return 0;
}
