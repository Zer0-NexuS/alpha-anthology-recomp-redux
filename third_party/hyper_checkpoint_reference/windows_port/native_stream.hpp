#pragma once
#include <cstddef>
#include <memory>

// Original ADX bytes, read incrementally from a verified ROM ZIP entry.
// Previously read bytes remain resident for exact, immediate loop restarts.
class NativeAudioStream {
public:
 virtual ~NativeAudioStream()=default;
 virtual size_t size()const=0;
 virtual size_t resident_bytes()const=0;
 virtual void read(size_t offset,void* destination,size_t count)=0;
};
std::shared_ptr<NativeAudioStream> NativeOpenAudioStream(unsigned rom_index);
