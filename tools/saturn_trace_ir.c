/* Offline SH-2 decode export. No guest instruction executes here. */
#include "sh2_isa.h"
#include <stdio.h>
#include <stdint.h>
int main(void){
 unsigned core,pc,op;unsigned long long cycle;char tail[8];
 char line[160];
 while(fgets(line,sizeof(line),stdin)){
  if(sscanf(line,"%u %x %x %llu %7s",&core,&pc,&op,&cycle,tail)!=4 || core>1 || op>65535 || (pc&1))return 2;
  sh2_insn i = {0};
  int valid=sh2_decode((uint16_t)op,pc,&i);
  printf("{\"core\":%u,\"pc\":%u,\"raw\":%u,\"first_cycle\":%llu,\"valid\":%s,\"op\":%u,\"flags\":%u,\"n\":%u,\"m\":%u,\"size\":%u,\"imm\":%d,\"disp\":%d,\"target\":%u}\n",
   core,pc,op,cycle,valid?"true":"false",i.op,i.flags,i.n,i.m,i.size,i.imm,i.disp,i.target);
 }
 return ferror(stdin)||ferror(stdout)?3:0;
}
