#pragma once
#include <cstdlib>
#ifdef _WIN32
#include <malloc.h>
#endif
inline void *AllocateAlignedMemory(size_t size, size_t alignment) {
#ifdef _WIN32
    return _aligned_malloc(size ? size : 1, alignment);
#else
    void *result = nullptr;
    return posix_memalign(&result, alignment, size ? size : 1) ? nullptr : result;
#endif
}
inline void FreeAlignedMemory(void *p) {
#ifdef _WIN32
    _aligned_free(p);
#else
    std::free(p);
#endif
}
