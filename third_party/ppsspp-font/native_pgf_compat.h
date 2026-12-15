#pragma once
/* Project host bindings for the standalone PGF font codec. Windows x64 and
 * the validation host are little-endian. No PSP instruction execution. */
#include <cstdint>
#include <cstring>
#include <cstdio>
#include <cassert>
#include <bit>
#include <psprecomp/mem.h>
static_assert(std::endian::native==std::endian::little);
using u8=uint8_t;using u16=uint16_t;using u32=uint32_t;
using u64=uint64_t;
using s8=int8_t;using s16=int16_t;using s32=int32_t;
using u16_le=uint16_t;using u32_le=uint32_t;using s16_le=int16_t;using s32_le=int32_t;using float_le=float;
#define COMMON_LITTLE_ENDIAN 1
#define ARRAY_SIZE(a) (sizeof(a)/sizeof((a)[0]))
#define _dbg_assert_msg_(condition,...) assert(condition)
#define DEBUG_LOG(category,...) ((void)0)
#define ERROR_LOG(category,...) do{fprintf(stderr,__VA_ARGS__);fputc('\n',stderr);}while(0)
#define WARN_LOG_ONCE(id,category,...) do{static bool warned=false;if(!warned){warned=true;ERROR_LOG(category,__VA_ARGS__);}}while(0)
#define ERROR_LOG_REPORT_ONCE(id,category,...) WARN_LOG_ONCE(id,category,__VA_ARGS__)
namespace Memory {
inline bool IsValidRange(uint32_t addr,uint32_t size){return psp_mem_ptr(addr,size)!=nullptr;}
inline uint8_t ReadUnchecked_U8(uint32_t addr){return psp_read8(addr);}
inline uint32_t ReadUnchecked_U32(uint32_t addr){return psp_read32(addr);}
inline void WriteUnchecked_U8(uint8_t value,uint32_t addr){psp_write8(addr,value);}
inline void WriteUnchecked_U32(uint32_t value,uint32_t addr){psp_write32(addr,value);}
}

