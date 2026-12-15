/* Digital pad truth tables from the pinned Ymir ControlPad/PeripheralPort. */
#include "saturn.h"
#include "runtime.h"
#include "controller_ports.h"
#include <stdio.h>
#include <stdlib.h>
static unsigned checks;
static void check(int ok){++checks;if(!ok){fprintf(stderr,"Saturn controller check %u failed\n",checks);exit(1);}}
static unsigned bit(uint16_t buttons,unsigned mask){return !(buttons&mask);}
static uint8_t phase(uint16_t b,unsigned select){
 switch(select){
 case 0x60:return 0x74|(bit(b,ALPHA_SATURN_L)<<3);
 case 0x20:return 0x30|(bit(b,ALPHA_SATURN_RIGHT)<<3)|(bit(b,ALPHA_SATURN_LEFT)<<2)|(bit(b,ALPHA_SATURN_DOWN)<<1)|bit(b,ALPHA_SATURN_UP);
 case 0x40:return 0x50|(bit(b,ALPHA_SATURN_START)<<3)|(bit(b,ALPHA_SATURN_A)<<2)|(bit(b,ALPHA_SATURN_C)<<1)|bit(b,ALPHA_SATURN_B);
 default:return 0x10|(bit(b,ALPHA_SATURN_R)<<3)|(bit(b,ALPHA_SATURN_X)<<2)|(bit(b,ALPHA_SATURN_Y)<<1)|bit(b,ALPHA_SATURN_Z);
 }
}
static void packet(saturn *s){
 s->smpc_reg[0x01]=0;s->smpc_reg[0x03]=0x08;s->smpc_reg[0x05]=0xf0;
 smpc_command(s,0x10);s->clk+=240;smpc_tick(s);
}
int main(void){
 saturn *s=calloc(1,sizeof(*s)),*other=calloc(1,sizeof(*other));check(s&&other);saturn_init(s);saturn_init(other);
 uint8_t lo,hi;check(!alpha_saturn_pad2_get(s,&lo,&hi));check(smpc_pdr_read(s,1)==0);
 check(alpha_saturn_pad2_attach(s));check(alpha_saturn_pad2_attach(other));check(alpha_saturn_pad2_set(other,ALPHA_SATURN_A));
 const unsigned buttons[13]={ALPHA_SATURN_B,ALPHA_SATURN_C,ALPHA_SATURN_A,ALPHA_SATURN_START,
  ALPHA_SATURN_UP,ALPHA_SATURN_DOWN,ALPHA_SATURN_LEFT,ALPHA_SATURN_RIGHT,ALPHA_SATURN_L,
  ALPHA_SATURN_Z,ALPHA_SATURN_Y,ALPHA_SATURN_X,ALPHA_SATURN_R};
 const unsigned selects[4]={0x60,0x20,0x40,0};
 for(unsigned value=0;value<8192;++value){
  uint16_t first=0;for(unsigned i=0;i<13;++i)if(value&(1u<<i))first|=buttons[i];
  uint16_t second=first^0xf8ffu;s->pad1_lo=first;s->pad1_hi=first>>8;check(alpha_saturn_pad2_set(s,second));
  for(unsigned i=0;i<4;++i){
   s->smpc_reg[0x79]=s->smpc_reg[0x7b]=0x60;s->smpc_reg[0x75]=s->smpc_reg[0x77]=selects[i];
   check(smpc_pdr_read(s,0)==phase(first,selects[i]));check(smpc_pdr_read(s,1)==phase(second,selects[i]));
  }
  s->smpc_reg[0x7b]=0x40;s->smpc_reg[0x77]=0x40;check(smpc_pdr_read(s,1)==0x74);
  s->smpc_reg[0x77]=0;check(smpc_pdr_read(s,1)==0x35);
  packet(s);const uint8_t expected[8]={0xf1,0x02,(uint8_t)~first,(uint8_t)(~(first>>8)|7),
   0xf1,0x02,(uint8_t)~second,(uint8_t)(~(second>>8)|7)};
  for(unsigned i=0;i<8;++i)check(s->smpc_reg[0x21+2*i]==expected[i]);
  check(s->smpc_reg[0x31]==0xff && !s->ib_active);
 }
 check(alpha_saturn_pad2_get(other,&lo,&hi) && lo==ALPHA_SATURN_A && hi==0);
 check(!alpha_saturn_pad2_set(s,0x0700));alpha_saturn_pad2_detach(s);check(smpc_pdr_read(s,1)==0);
 packet(s);check(s->smpc_reg[0x29]==0xf0);alpha_saturn_pad2_detach(other);
 free(s);free(other);printf("{\"passed\":true,\"checks\":%u,\"button_combinations\":8192,\"ports\":2}\n",checks);return 0;
}
