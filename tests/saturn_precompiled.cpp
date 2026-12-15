#include "shaders/embedded.h"
#include "shaders/precompiled.h"
#include <sodium.h>
#include <cassert>
#include <cstdio>
#include <cstring>
int main(){
 assert(sodium_init()>=0);const char *sources[]={alpha::saturn::shaders::vdp1,alpha::saturn::shaders::vdp2,alpha::saturn::shaders::presentation,alpha::saturn::shaders::restore_canvas};unsigned total=0;
 for(const char *source:sources){crypto_hash_sha256_state h;crypto_hash_sha256_init(&h);constexpr char contract[]="alpha-d3d11-cs5-main-ieee-source-v2";crypto_hash_sha256_update(&h,reinterpret_cast<const unsigned char*>(contract),sizeof(contract));crypto_hash_sha256_update(&h,reinterpret_cast<const unsigned char*>(source),std::strlen(source));std::array<unsigned char,32> key{};crypto_hash_sha256_final(&h,key.data());auto *saved=alpha::saturn::precompiled::find(key);assert(saved&&saved->size>32&&!std::memcmp(saved->bytes,"DXBC",4));total+=saved->size;key[0]^=1;assert(!alpha::saturn::precompiled::find(key));}
 std::printf("{\"passed\":true,\"actual_embedded_sources_matched\":4,\"changed_sources_rejected\":4,\"native_sm5_bytecode_bytes\":%u,\"runtime_compilation_required\":false,\"windows_gpu_execution\":false}\n",total);
}
