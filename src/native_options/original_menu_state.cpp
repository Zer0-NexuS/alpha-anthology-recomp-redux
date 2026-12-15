#include "original_gold_menu.h"
#include <sodium.h>
#include <algorithm>
#include <bit>
#include <cstring>

namespace alpha::native_options {
namespace {
constexpr size_t elfBytes=572352,headerBytes=80,stateLimit=2*1024*1024;
struct Writer {
    std::vector<uint8_t> data;
    void number(uint64_t value,unsigned bytes){for(unsigned n=0;n<bytes;++n)data.push_back(value>>(n*8));}
    void bytes(std::span<const uint8_t> value){data.insert(data.end(),value.begin(),value.end());}
    void text(const std::string& value){number(value.size(),4);bytes({reinterpret_cast<const uint8_t*>(value.data()),value.size()});}
};
struct Reader {
    std::span<const uint8_t> data;size_t at=0;
    std::span<const uint8_t> bytes(size_t count){if(count>data.size()-at)throw std::runtime_error("Truncated original menu state");auto out=data.subspan(at,count);at+=count;return out;}
    uint64_t number(unsigned count){uint64_t out=0;auto value=bytes(count);for(unsigned n=0;n<count;++n)out|=uint64_t(value[n])<<(n*8);return out;}
    unsigned count(unsigned maximum){auto out=number(4);if(out>maximum)throw std::runtime_error("Original menu state count exceeds layout");return unsigned(out);}
    std::string text(unsigned maximum){auto value=bytes(count(maximum));return {reinterpret_cast<const char*>(value.data()),value.size()};}
};
void require(bool ok,const char* error){if(!ok)throw std::runtime_error(error);}
void context(Writer& w,const Context& c){
    for(const auto& reg:c.registers){w.number(reg.low,8);w.number(reg.high,8);}
    for(auto value:c.floatingBits)w.number(value,4);
    for(auto value:{c.multiplyHigh,c.multiplyLow,c.multiplyHigh1,c.multiplyLow1})w.number(value,8);
    w.number(c.pc,4);
}
Context context(Reader& r){
    Context c;for(auto& reg:c.registers){reg.low=r.number(8);reg.high=r.number(8);}
    for(auto& value:c.floatingBits)value=r.number(4);
    c.multiplyHigh=r.number(8);c.multiplyLow=r.number(8);c.multiplyHigh1=r.number(8);c.multiplyLow1=r.number(8);c.pc=r.number(4);return c;
}
void geometry(Writer& w,int x,int y,int width,int height){for(int value:{x,y,width,height})w.number(std::bit_cast<uint32_t>(int32_t(value)),4);}
void geometry(Reader& r,int& x,int& y,int& width,int& height){
    x=std::bit_cast<int32_t>(uint32_t(r.number(4)));y=std::bit_cast<int32_t>(uint32_t(r.number(4)));
    width=std::bit_cast<int32_t>(uint32_t(r.number(4)));height=std::bit_cast<int32_t>(uint32_t(r.number(4)));
    require(x>=-1048576&&x<=1048576&&y>=-1048576&&y<=1048576&&width>=0&&width<=4096&&height>=0&&height<=4096,"Invalid original menu state geometry");
}
}

void OriginalGoldMenu::initializeStateIdentity(std::span<const uint8_t> module,std::span<const uint8_t> elf,std::span<const uint8_t> resident){
    originalImage.reserve(module.size()+elf.size()+resident.size());
    originalImage.insert(originalImage.end(),module.begin(),module.end());originalImage.insert(originalImage.end(),elf.begin(),elf.end());originalImage.insert(originalImage.end(),resident.begin(),resident.end());
    crypto_hash_sha256_state hash;crypto_hash_sha256_init(&hash);
    crypto_hash_sha256_update(&hash,originalImage.data(),originalImage.size());
    if(!externalImage.empty())crypto_hash_sha256_update(&hash,externalImage.data(),externalImage.size());
    crypto_hash_sha256_final(&hash,sourceIdentity.data());
}

std::vector<uint8_t> OriginalGoldMenu::snapshot() const {
    Writer w;context(w,task);w.number(completed,1);w.number(entryModifier,2);
    for(auto value:previousHeld)w.number(value,2);for(auto value:previousRawHeld)w.number(value,2);
    w.bytes(scratch);w.number(dirtyPages.count(),4);
    for(unsigned page=0;page<dirtyPages.size();++page)if(dirtyPages[page]){w.number(page,4);w.bytes({memory.data()+page*4096,4096});}
    w.number(texts.size(),4);for(const auto& command:texts){w.number(command.source,4);w.number(command.color,4);geometry(w,command.x,command.y,command.width,command.height);w.number(command.shiftJis.size(),4);w.bytes(command.shiftJis);}
    w.number(icons.size(),4);for(const auto& command:icons){w.number(command.index,4);geometry(w,command.x,command.y,command.width,command.height);}
    w.number(rectangles.size(),4);for(const auto& command:rectangles){w.number(command.color,4);geometry(w,command.x,command.y,command.width,command.height);}
    w.number(drawOrder.size(),4);for(const auto& command:drawOrder){w.number(command.kind,1);w.number(command.index,4);}
    w.text(storageStatus);require(w.data.size()+headerBytes<=stateLimit,"Original menu state exceeds bounded snapshot layout");
    Writer header;header.bytes({reinterpret_cast<const uint8_t*>("AANMST01"),8});header.number(1,4);header.number(w.data.size(),4);header.bytes(sourceIdentity);
    std::array<uint8_t,32> hash{};crypto_hash_sha256(hash.data(),w.data.data(),w.data.size());header.bytes(hash);header.bytes(w.data);return std::move(header.data);
}

void OriginalGoldMenu::restoreSnapshot(std::span<const uint8_t> incoming){
    require(incoming.size()>=headerBytes&&incoming.size()<=stateLimit,"Invalid original menu state size");
    Reader header{incoming};const auto magic=header.bytes(8);require(!std::memcmp(magic.data(),"AANMST01",8),"Incompatible original menu state");
    require(header.number(4)==1&&header.number(4)==incoming.size()-headerBytes,"Incompatible original menu state layout");
    const auto identity=header.bytes(32);require(std::equal(identity.begin(),identity.end(),sourceIdentity.begin()),"Original menu state source differs");
    const auto expected=header.bytes(32);const auto payload=incoming.subspan(headerBytes);std::array<uint8_t,32> hash{};crypto_hash_sha256(hash.data(),payload.data(),payload.size());
    require(std::equal(expected.begin(),expected.end(),hash.begin()),"Corrupt original menu state");
    Reader reader{payload};auto nextTask=context(reader);const auto done=reader.number(1);const uint16_t modifier=reader.number(2);
    require(done<=1&&(modifier==0||std::find(definition.hiddenEntryModifiers.begin(),definition.hiddenEntryModifiers.end(),modifier)
            !=definition.hiddenEntryModifiers.end()),"Invalid original menu task flags");
    require(done?nextTask.pc==definition.finishTask:(nextTask.pc>=definition.codeBegin&&nextTask.pc<definition.codeEnd&&!(nextTask.pc&3)),"Invalid original menu task position");
    require(!nextTask.registers[0].low&&!nextTask.registers[0].high,"Invalid original menu zero register");
    std::array<uint16_t,2> nextHeld{},nextRaw{};for(auto& value:nextHeld)value=reader.number(2);for(auto& value:nextRaw)value=reader.number(2);
    const auto savedScratch=reader.bytes(0x4000);std::vector<uint8_t> nextScratch(savedScratch.begin(),savedScratch.end());
    const auto moduleBytes=definition.moduleBytes;
    std::vector<uint8_t> nextMemory(memory.size());
    std::copy_n(originalImage.begin(),moduleBytes,nextMemory.begin()+0x1f0000);
    std::copy(originalImage.begin()+moduleBytes+512,originalImage.begin()+moduleBytes+elfBytes,nextMemory.begin()+0x100000);
    std::copy(originalImage.begin()+moduleBytes+elfBytes,originalImage.end(),nextMemory.begin()+0x1c8000);
    std::copy(externalImage.begin(),externalImage.end(),nextMemory.begin()+definition.externalDataAt);
    std::bitset<8192> nextDirty;const unsigned pages=reader.count(8192);int previousPage=-1;
    auto originalByte=[&](uint32_t address)->int{
        if(address>=definition.externalDataAt&&address-definition.externalDataAt<externalImage.size())return externalImage[address-definition.externalDataAt];
        if(address>=0x1f0000&&address-0x1f0000<moduleBytes)return originalImage[address-0x1f0000];
        if(address>=0x100000&&address-0x100000<elfBytes-512)return originalImage[moduleBytes+512+address-0x100000];
        const auto resident=originalImage.size()-moduleBytes-elfBytes;
        if(address>=0x1c8000&&address-0x1c8000<resident)return originalImage[moduleBytes+elfBytes+address-0x1c8000];return -1;
    };
    for(unsigned n=0;n<pages;++n){
        const unsigned page=reader.count(8191);require(int(page)>previousPage,"Duplicate or unordered original menu state pages");previousPage=page;const auto value=reader.bytes(4096);
        for(unsigned byte=0;byte<4096;++byte){
            const unsigned address=page*4096+byte;const int original=originalByte(address);
            bool writablePalette=address>=definition.paletteAt&&address<definition.paletteAt+definition.paletteBytes;
            if(writablePalette&&definition.paletteMutableBytes){
                const auto offset=address-definition.paletteAt;
                writablePalette=std::any_of(definition.paletteMutableOffsets.begin(),definition.paletteMutableOffsets.end(),
                    [&](uint32_t start){return offset>=start&&offset-start<definition.paletteMutableBytes;});
            }
            const bool writableSource=writablePalette
                ||(address>=definition.listTable+4&&address<definition.listTable+8);
            require(original<0||writableSource||value[byte]==original,"Original menu state changes immutable source");
        }
        std::copy(value.begin(),value.end(),nextMemory.begin()+page*4096);nextDirty.set(page);
    }
    if(definition.nativeRegionAt){
        const unsigned at=definition.nativeRegionAt;
        require(at+1<nextMemory.size(),"Original native menu region address is invalid");
        const unsigned region=nextMemory[at]|unsigned(nextMemory[at+1])<<8;
        require(region<=12&&!(region&1),"Invalid original native menu region");
    }
    for(unsigned page=0x19d1000/4096;page<0x19d4000/4096;++page)require(nextDirty[page],"Original menu state omits its saved image");
    std::vector<TextCommand> nextTexts(reader.count(512));for(auto& command:nextTexts){command.source=reader.number(4);command.color=reader.number(4);geometry(reader,command.x,command.y,command.width,command.height);const auto value=reader.bytes(reader.count(4096));command.shiftJis.assign(value.begin(),value.end());}
    std::vector<IconCommand> nextIcons(reader.count(512));for(auto& command:nextIcons){command.index=reader.count(255);geometry(reader,command.x,command.y,command.width,command.height);}
    std::vector<RectangleCommand> nextRectangles(reader.count(512));for(auto& command:nextRectangles){command.color=reader.number(4);geometry(reader,command.x,command.y,command.width,command.height);}
    std::vector<DrawOrder> nextOrder(reader.count(1536));for(auto& command:nextOrder){
        const unsigned kind=reader.number(1);command.index=reader.number(4);require(kind<=2,"Invalid original menu draw order kind");command.kind=DrawOrder::Kind(kind);
        require(command.index<(kind==DrawOrder::Text?nextTexts.size():kind==DrawOrder::Icon?nextIcons.size():nextRectangles.size()),"Invalid original menu draw order index");
    }
    auto nextStatus=reader.text(512);require(reader.at==payload.size(),"Trailing original menu state bytes");
    require(nextOrder.size()==nextTexts.size()+nextIcons.size()+nextRectangles.size(),"Incomplete original menu draw order");
    bind(nextTask); // Allocate callback storage before committing any state.
    memory.swap(nextMemory);scratch.swap(nextScratch);task=std::move(nextTask);completed=done;entryModifier=modifier;
    previousHeld=nextHeld;previousRawHeld=nextRaw;dirtyPages=nextDirty;
    texts=std::move(nextTexts);icons=std::move(nextIcons);rectangles=std::move(nextRectangles);drawOrder=std::move(nextOrder);storageStatus=std::move(nextStatus);
}
}
