/* ABI glue for the supplied, pinned A3MX SAS implementation (GPL-2.0-or-later).
 * Ordered native game calls own the CPU state; the mixer executes native C. */
#pragma once
#include <psprecomp/hle.h>
#include <psprecomp/mem.h>
#include <stdio.h>
#include <stdlib.h>
typedef psp_cpu_state Cpu;
#define ARG(n) psp_arg(n)
#define RET(v) do { psp_ret((uint32_t)(v)); return; } while (0)
#define HOST(a) psp_mem_ptr((uint32_t)(a),1)
#define TRACE(...) do { if(getenv("PSPRECOMP_TRACE_SAS")){fprintf(stderr,"MAX_SAS ");fprintf(stderr,__VA_ARGS__);fputc('\n',stderr);} } while (0)
