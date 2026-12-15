// Read-only original ARM interpreter coverage, retained by image and address.
#include <array>
#include <cstdio>
#include <cstdlib>
static void alphaNaomiObserveArm(unsigned pc,unsigned opcode,unsigned entry)
{
    static const char* path=std::getenv("ALPHA_NAOMI_ORIGINAL_ARM_TRACE");
    if(!path)return;
    const unsigned image=entry==0xea000142?0:entry==0xea00003e?1:2;
    if(image==2)return; // This reference contains only the two retained programs.
    if((pc&3)||pc>=0x40000)std::_Exit(2);
    static std::array<std::array<bool,65536>,2> seen{};
    static std::array<std::array<unsigned,65536>,2> words{};
    if(seen[image][pc/4]) {
        if(words[image][pc/4]!=opcode)std::_Exit(2);
        return;
    }
    seen[image][pc/4]=true;words[image][pc/4]=opcode;
    static std::FILE* file=std::fopen(path,"w");
    if(!file)std::_Exit(2);
    std::fprintf(file,"{\"image\":\"%s\",\"pc\":\"0x%08x\",\"opcode\":\"0x%08x\"}\n",
        image?"game":"bios",pc,opcode);std::fflush(file);
}
