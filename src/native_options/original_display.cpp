#include "original_display.h"
#include "original_menu.h"
#include <algorithm>

namespace alpha::native_options {
namespace {
constexpr uint32_t host=0x200000,save=0x210000,done=0xffff0000;
constexpr std::array<uint32_t,7> ports{0,0x20,0x70,0x80,0x90,0xa0,0xd0};
struct Math {
    std::array<uint8_t,2048> data{};
    std::array<uint8_t,6> image;
    std::array<uint64_t,7> registers{};
    Context context;
    void store(unsigned at,uint32_t value){for(unsigned n=0;n<4;++n)data[at+n]=value>>(8*n);}
    uint32_t get(unsigned at)const{uint32_t v=0;for(unsigned n=0;n<4;++n)v|=uint32_t(data[at+n])<<(8*n);return v;}
    explicit Math(std::array<uint8_t,6> fields):image(fields){
        // Exact progressive output fields in the retained original PS2
        // eeMemory reference, host19D0000. Buffer addresses do not affect math.
        for(auto [at,value]:std::array<std::pair<unsigned,unsigned>,10>{{
            {0x238,2},{0x23c,0},{0x240,640},{0x244,448},{0x248,640},
            {0x24c,448},{0x250,0},{0x254,58},{0x258,1},{0x25c,1}}})store(at,value);
        context.read=[this](uint32_t at,unsigned count)->uint64_t{
            if(at==0x19e438&&count==4)return save;
            if(at==0x19e448&&count==4)return host;
            const uint8_t* bytes=nullptr;
            if(at>=host&&at-host<data.size()&&count<=data.size()-(at-host))bytes=data.data()+at-host;
            if(at>=save&&at-save<image.size()&&count<=image.size()-(at-save))bytes=image.data()+at-save;
            if(!bytes)throw std::runtime_error("Unbound original display math read");
            uint64_t value=0;for(unsigned n=0;n<count;++n)value|=uint64_t(bytes[n])<<(8*n);return value;
        };
        context.write=[this](uint32_t at,uint64_t value,unsigned count){
            if(at>=host&&at-host<data.size()&&count<=data.size()-(at-host)){
                for(unsigned n=0;n<count;++n)data[at-host+n]=value>>(8*n);return;
            }
            const auto found=std::find(ports.begin(),ports.end(),at-0x12000000);
            if(at>=0x12000000&&count==8&&found!=ports.end()){
                registers[found-ports.begin()]=value;return;
            }
            throw std::runtime_error("Unbound original display math write");
        };
    }
    void run(uint32_t entry){
        context.pc=entry;context.put(31,done);
        for(unsigned calls=0;calls<2048;++calls){
            // Original149F64 tail-calls cache synchronization after recording
            // the display registers. It has no presentation calculations.
            if(context.pc==done||context.pc==0x103890)return;
            if(!gold::dispatch(context))throw std::runtime_error("Unbound original display math service");
        }
        throw std::runtime_error("Original display math did not finish");
    }
};
}

OriginalDisplayProjection originalDisplayProjection(std::span<const uint8_t> image){
    Math math(originalDisplayFields(image));
    math.run(0x4b92a0);math.run(0x14ad50);math.run(0x149ba0);
    OriginalDisplayProjection result;result.registers=math.registers;
    result.sceneWidth=math.get(0x484);result.sceneHeight=math.get(0x488);
    result.sceneLeft=math.get(0x48c);result.sceneTop=math.get(0x490);
    const auto first=math.registers[3],second=math.registers[5];
    const auto width=double((first>>32&4095)+1),height=double((first>>44&2047)+1);
    // Offset relative to the original default DX636/DY51. Widescreen uses
    // the same normalized calibration over its expanded presentation area.
    result.offsetX=(double(first&4095)-636)/width;
    result.offsetY=(double(first>>12&2047)-51)/height;
    result.secondCircuitY=(double(second>>12&2047)-double(first>>12&2047))/height;
    result.firstCircuitAlpha=unsigned(math.registers[0]>>8&255);
    result.linear=math.image[3]!=0;
    if(result.firstCircuitAlpha>128||result.sceneWidth>640||result.sceneHeight>448)
        throw std::runtime_error("Original display result exceeds its native range");
    return result;
}
}
