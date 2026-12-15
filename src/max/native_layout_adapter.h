#pragma once
/* Adapter for the supplied A3MX native geometry sources. No CPU interpreter
 * or software renderer is used. All guest calls below resolve to AOT C. */
#include <psprecomp/cpu.h>
#include <psprecomp/mem.h>
#include <psprecomp/dispatch.h>
#include <psprecomp/hle.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <limits.h>
#include <math.h>
typedef psp_cpu_state Cpu;
typedef uint32_t gaddr;
static inline void *guest_ptr(gaddr a){void *p=psp_mem_ptr(a,1);if(!p){(void)psp_read8(a);abort();}return p;}
static inline int32_t CVT_TRUNC(Cpu *c,float v){(void)c;if(v!=v||v>=2147483648.0f)return INT32_MAX;if(v< -2147483648.0f)return INT32_MIN;return (int32_t)v;}
typedef void (*GuestFunc)(Cpu*);
static inline uint32_t guest_call(Cpu *c,GuestFunc f,uint32_t a,uint32_t b,uint32_t d,uint32_t e,uint32_t g){c->r[4]=a;c->r[5]=b;c->r[6]=d;c->r[7]=e;c->r[8]=g;f(c);return c->r[2];}
#define CALL0(f) guest_call(c,f,0,0,0,0,0)
#define CALL1(f,a) guest_call(c,f,a,0,0,0,0)
#define CALL2(f,a,b) guest_call(c,f,a,b,0,0,0)
#define CALL3(f,a,b,d) guest_call(c,f,a,b,d,0,0)
#define CALL4(f,a,b,d,e) guest_call(c,f,a,b,d,e,0)
#define CALL5(f,a,b,d,e,g) guest_call(c,f,a,b,d,e,g)
#define ARG(n) (c->r[4+(n)])
#define RETURN(v) (c->r[2]=(uint32_t)(v))
#define SFA_FUNC(addr,name) static void name(Cpu*);void f_##addr(Cpu *c){name(c);}static void name(Cpu *c)
#define SFA_FUNC_WRAPPED(addr,name,ext) SFA_FUNC(addr,name)
#define COVERAGE(addr) ((void)0)
void alpha_max_native_layout_mode(int value);
int alpha_max_native_layout_wide(void);
int alpha_max_native_layout_intro(void);
int alpha_max_native_stage_side(void);
