#pragma once
#include "saturn.h"
#include <sodium.h>
#include <string.h>
static void hash(crypto_hash_sha256_state *h,const char *name,const void *data,size_t size){
 uint64_t n=size;crypto_hash_sha256_update(h,(const unsigned char *)name,strlen(name)+1);
 crypto_hash_sha256_update(h,(const unsigned char *)&n,sizeof(n));crypto_hash_sha256_update(h,(const unsigned char *)data,size);
}
static void cpu_hash(crypto_hash_sha256_state *h,const char *name,const sh2 *c){
 uint32_t data[29];memcpy(data,c->r,sizeof(c->r));data[16]=c->pc;data[17]=c->pr;data[18]=c->sr;
 data[19]=c->gbr;data[20]=c->vbr;data[21]=c->mach;data[22]=c->macl;data[23]=c->sleeping;data[24]=c->halted;
 data[25]=c->cycles;data[26]=c->cycles>>32;data[27]=c->run_target;data[28]=c->run_target>>32;hash(h,name,data,sizeof(data));
}
static void state_hash(const saturn *s,char hex[65]){
 crypto_hash_sha256_state h;crypto_hash_sha256_init(&h);cpu_hash(&h,"master",&s->master);cpu_hash(&h,"slave",&s->slave);
 uint32_t cpu[28];const m68k *m=&s->sound_cpu;memcpy(cpu,m->d,sizeof(m->d));memcpy(cpu+8,m->a,sizeof(m->a));
 cpu[16]=m->pc;cpu[17]=m->usp;cpu[18]=m->ssp;cpu[19]=m->sr;cpu[20]=m->stopped;cpu[21]=m->halted;
 cpu[22]=m->in_exception;cpu[23]=m->stepping;cpu[24]=m->cycles;cpu[25]=m->cycles>>32;cpu[26]=m->irq_level;cpu[27]=m->irq_vector;
 hash(&h,"sound_cpu",cpu,sizeof(cpu));
#define REGION(field) hash(&h,#field,&s->field,sizeof(s->field))
 REGION(wram_l);REGION(wram_h);REGION(alpha_dram4);REGION(vdp1_vram);REGION(vdp1_fb);REGION(vdp2_vram);REGION(cram);REGION(sound_ram);
 REGION(scsp_reg);REGION(scsp_slot);REGION(dsp);REGION(scu_dsp);
#undef REGION
 unsigned char digest[32];crypto_hash_sha256_final(&h,digest);sodium_bin2hex(hex,65,digest,32);
}
