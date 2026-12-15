// Read-only original MIE request/reply capture; development reference only.
#include <cstdio>
#include <cstdlib>
static void alphaNaomiObserveMaple(const u32* request,u32 request_bytes,
                                   const u32* response,u32 response_bytes)
{
    static const char* path=std::getenv("ALPHA_NAOMI_MAPLE_TRACE");
    if(!path)return;
    static unsigned count=0;
    if(count++>=20000)return; // Bound diagnostic output without changing emulation.
    if(request_bytes>65536||response_bytes>65536)std::_Exit(2);
    static std::FILE* file=std::fopen(path,"w");
    if(!file)std::_Exit(2);
    std::fputs("{\"in\":\"",file);
    for(unsigned i=0;i<request_bytes;++i)std::fprintf(file,"%02x",reinterpret_cast<const u8*>(request)[i]);
    std::fputs("\",\"out\":\"",file);
    for(unsigned i=0;i<response_bytes;++i)std::fprintf(file,"%02x",reinterpret_cast<const u8*>(response)[i]);
    std::fputs("\"}\n",file);std::fflush(file);
}
