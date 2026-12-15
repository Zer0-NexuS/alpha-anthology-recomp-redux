/* Host-native save services over the existing, atomically persisted backup
 * image. The public BUP ABI is documented by SEGA's Backup Library manual.
 * The volume is 512 64-byte blocks, exposed on the odd bytes of 64 KiB RAM.
 * No firmware library is unpacked or executed. */
#include "native_save.h"
#include "native_boot.h"
#include <stdlib.h>
#include <string.h>
enum {OK=0,NON=1,UNFORMAT=2,FULL=4,NOT_FOUND=5,FOUND=6,NO_MATCH=7,BROKEN=8};
typedef struct {unsigned blocks[512],count,used,offset,size;} chain;
static unsigned rd(const unsigned char *v,unsigned a){return a<32768?v[a*2+1]:0;}
static void wr(unsigned char *v,unsigned a,unsigned x){if(a<32768)v[a*2+1]=(unsigned char)x;}
static unsigned word(const unsigned char *v,unsigned a){return rd(v,a)<<8|rd(v,a+1);}
static unsigned lng(const unsigned char *v,unsigned a){return word(v,a)<<16|word(v,a+2);}
static void putlong(unsigned char *v,unsigned a,unsigned n){for(unsigned i=0;i<4;++i)wr(v,a+i,n>>(24-i*8));}
static int formatted(const unsigned char *v){const char *h="BackUpRam Format";for(unsigned i=0;i<64;++i)if(rd(v,i)!=(unsigned char)h[i%16])return 0;return 1;}
static int next_byte(chain *c,unsigned *at){
 if(c->offset==64){if(++c->used>=c->count)return 0;c->offset=4;}
 *at=c->blocks[c->used]*64+c->offset++;return 1;
}
static int parse(const unsigned char *v,unsigned first,chain *c){
 memset(c,0,sizeof(*c));c->blocks[0]=first;c->count=1;c->offset=34;c->size=lng(v,first*64+30);
 if(first<2||first>=512||!(rd(v,first*64)&128)||c->size>32768)return 0;
 unsigned seen[512]={0};seen[first]=1;
 for(unsigned n=0;n<512;++n){unsigned a,b;if(!next_byte(c,&a)||!next_byte(c,&b))return 0;unsigned block=rd(v,a)<<8|rd(v,b);
  if(!block){chain check=*c;for(unsigned i=0;i<c->size;++i)if(!next_byte(&check,&a))return 0;return 1;}
  if(block<2||block>=512||seen[block]||c->count>=512)return 0;
  seen[block]=1;c->blocks[c->count++]=block;
 }
 return 0;
}
static int allocation(const unsigned char *v,unsigned char used[512]){
 memset(used,0,512);used[0]=used[1]=1;
 for(unsigned b=2;b<512;++b)if(rd(v,b*64)&128){chain c;if(!parse(v,b,&c))return 0;
  for(unsigned i=0;i<c.count;++i){if(used[c.blocks[i]])return 0;used[c.blocks[i]]=1;}
 }
 return 1;
}
static unsigned name_match(saturn *s,const unsigned char *v,unsigned block,unsigned address,int prefix){
 for(unsigned i=0;i<11;++i){unsigned c=address?bus_r8(s,address+i):0;if(!c&&prefix)return 1;if(c!=rd(v,block*64+4+i))return 0;}return 1;
}
static unsigned find(saturn *s,unsigned address,int prefix,unsigned after){
 for(unsigned b=after;b<512;++b)if((rd(s->bup,b*64)&128)&&name_match(s,s->bup,b,address,prefix))return b;return 0;
}
static void remove_file(unsigned char *v,const chain *c){for(unsigned i=0;i<c->count;++i)for(unsigned j=0;j<64;++j)wr(v,c->blocks[i]*64+j,0);}
static unsigned transfer(sh2 *c,unsigned slot){
 saturn *s=c->sys;unsigned b=find(s,c->r[5],0,2);chain f;
 if(!b)return NOT_FOUND;
 if(!parse(s->bup,b,&f))return BROKEN;
 if(slot==0x398){remove_file(s->bup,&f);return OK;}
 for(unsigned i=0;i<f.size;++i){unsigned at;if(!next_byte(&f,&at))return BROKEN;
  if(slot==0x3a0){if(rd(s->bup,at)!=bus_r8(s,c->r[6]+i))return NO_MATCH;}
  else bus_w8(s,c->r[6]+i,(unsigned char)rd(s->bup,at));
 }
 return OK;
}
static unsigned write_file(sh2 *c){
 saturn *s=c->sys;unsigned count=bus_r32(s,c->r[5]+28);if(count>32768)return FULL;
 unsigned char *v=malloc(BUP_SIZE);if(!v)return BROKEN;memcpy(v,s->bup,BUP_SIZE);
 unsigned old=find(s,c->r[5],0,2);chain prior;
 if(old){if(c->r[7]){free(v);return FOUND;}if(!parse(v,old,&prior)){free(v);return BROKEN;}remove_file(v,&prior);}
 unsigned char used[512];if(!allocation(v,used)){free(v);return BROKEN;}
 unsigned needed=(count+30+57)/58;chain f={0};
 for(unsigned b=2;b<512&&f.count<needed;++b)if(!used[b])f.blocks[f.count++]=b;
 if(f.count!=needed){free(v);return FULL;}
 for(unsigned i=0;i<f.count;++i)for(unsigned j=0;j<64;++j)wr(v,f.blocks[i]*64+j,0);
 unsigned base=f.blocks[0]*64;wr(v,base,128);
 for(unsigned i=0;i<11;++i)wr(v,base+4+i,bus_r8(s,c->r[5]+i));
 wr(v,base+15,bus_r8(s,c->r[5]+23));
 for(unsigned i=0;i<10;++i)wr(v,base+16+i,bus_r8(s,c->r[5]+12+i));
 putlong(v,base+26,bus_r32(s,c->r[5]+24));putlong(v,base+30,count);
 f.offset=34;
 for(unsigned i=1;i<=f.count;++i){unsigned a,b;if(!next_byte(&f,&a)||!next_byte(&f,&b)){free(v);return BROKEN;}unsigned n=i==f.count?0:f.blocks[i];wr(v,a,n>>8);wr(v,b,n);}
 for(unsigned i=0;i<count;++i){unsigned a;if(!next_byte(&f,&a)){free(v);return BROKEN;}wr(v,a,bus_r8(s,c->r[6]+i));}
 memcpy(s->bup,v,BUP_SIZE);free(v);return OK;
}
static unsigned month_days(unsigned year,unsigned month){static const unsigned d[]={31,28,31,30,31,30,31,31,30,31,30,31};return d[month-1]+(month==2&&year%4==0);}
static unsigned calendar_encode(sh2 *c){
 saturn *s=c->sys;unsigned a=c->r[4],y=bus_r8(s,a),m=bus_r8(s,a+1),d=bus_r8(s,a+2),h=bus_r8(s,a+3),min=bus_r8(s,a+4);
 if(m<1||m>12||d<1||d>month_days(y,m)||h>23||min>59)return 0;
 unsigned days=0;for(unsigned i=0;i<y;++i)days+=365+(i%4==0);for(unsigned i=1;i<m;++i)days+=month_days(y,i);
 return ((days+d-1)*24+h)*60+min;
}
int alpha_saturn_native_save(sh2 *c,unsigned slot){
 saturn *s=c->sys;
 if(slot==0x358){
  if(c->r[4]<0x06000000u||c->r[4]>0x060fc000u||c->r[5]<0x06000000u||c->r[5]>0x060fdf88u||c->r[6]<0x06000000u||c->r[6]>0x060ffff4u)return 0;
  bus_w32(s,0x06000354u,c->r[5]);
  for(unsigned i=0;i<12;++i)bus_w32(s,c->r[5]+i*4u,ALPHA_SATURN_SYSTEM_BASE+0x180u+i*4u);
  bus_w32(s,c->r[6],0x00010001u);bus_w32(s,c->r[6]+4,0);bus_w32(s,c->r[6]+8,0);return 1;
 }
 if(slot==0x3a8){c->r[0]=calendar_encode(c);return 1;}
 if(slot==0x3a4){
  unsigned days=c->r[4]/1440u,minute=c->r[4]%1440u,weekday=(days+2)%7,y=0,m=1;
  while(days>=365+(y%4==0)){days-=365+(y%4==0);++y;}while(days>=month_days(y,m)){days-=month_days(y,m);++m;}
  unsigned result[]={y,m,days+1,minute/60,minute%60,weekday};for(unsigned i=0;i<6;++i)bus_w8(s,c->r[5]+i,(unsigned char)result[i]);return 1;
 }
 if(c->r[4]!=0){c->r[0]=NON;return 1;}
 if(slot==0x384){c->r[0]=c->r[5]?NON:OK;return 1;}
 if(slot==0x388){memset(s->bup,0,BUP_SIZE);for(unsigned i=0;i<BUP_SIZE;i+=2)s->bup[i]=255;for(unsigned i=0;i<64;++i)wr(s->bup,i,(unsigned char)"BackUpRam Format"[i%16]);c->r[0]=OK;return 1;}
 if(!formatted(s->bup)){c->r[0]=UNFORMAT;return 1;}
 unsigned char used[512];if(!allocation(s->bup,used)){c->r[0]=BROKEN;return 1;}
 switch(slot){
 case 0x38c:{unsigned free=0;for(unsigned i=2;i<512;++i)free+=!used[i];unsigned capacity=free*58u;capacity=capacity>30?capacity-30:0;unsigned required=(c->r[5]+30u+57u)/58u;
  unsigned values[]={32768,512,64,capacity,free,required?free/required:0};for(unsigned i=0;i<6;++i)bus_w32(s,c->r[6]+i*4u,values[i]);c->r[0]=OK;break;}
 case 0x390:c->r[0]=write_file(c);break;
 case 0x394:case 0x398:case 0x3a0:c->r[0]=transfer(c,slot);break;
 case 0x39c:{
  unsigned count=0;for(unsigned b=2;(b=find(s,c->r[5],1,b));++b)++count;
  if(count>c->r[6]){c->r[0]=0u-count;break;}
  unsigned out=c->r[7];
  for(unsigned b=2;(b=find(s,c->r[5],1,b));++b){chain f;if(!parse(s->bup,b,&f)){c->r[0]=BROKEN;return 1;}
   for(unsigned i=0;i<11;++i)bus_w8(s,out+i,rd(s->bup,b*64+4+i));bus_w8(s,out+11,0);
   for(unsigned i=0;i<10;++i)bus_w8(s,out+12+i,rd(s->bup,b*64+16+i));bus_w8(s,out+22,0);bus_w8(s,out+23,rd(s->bup,b*64+15));
   bus_w32(s,out+24,lng(s->bup,b*64+26));bus_w32(s,out+28,f.size);bus_w16(s,out+32,f.count);bus_w16(s,out+34,0);out+=36;
  }
  c->r[0]=count;break;
 }
 default:return 0;
 }
 return 1;
}
