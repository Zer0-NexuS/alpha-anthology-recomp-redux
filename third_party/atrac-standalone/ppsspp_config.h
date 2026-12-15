#pragma once
// Owned standalone feature adapter for the x64 Windows/development targets.
#define PPSSPP_ARCH(X) ALPHA_ATRAC_ARCH_##X
#define ALPHA_ATRAC_ARCH_X86 0
#if defined(__x86_64__) || defined(_M_X64)
#define ALPHA_ATRAC_ARCH_AMD64 1
#define ALPHA_ATRAC_ARCH_SSE2 1
#else
#define ALPHA_ATRAC_ARCH_AMD64 0
#define ALPHA_ATRAC_ARCH_SSE2 0
#endif
#define ALPHA_ATRAC_ARCH_ARM_NEON 0
#define ALPHA_ATRAC_ARCH_ARM64 0
