#include "original_gold_menu.h"
#include "original_menu.h"
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <sstream>
#include <sodium.h>

namespace alpha::native_options {
namespace {
constexpr uint32_t saveAt = 0x19d1000, backupAt = 0x19d4000;
constexpr uint32_t gameAt = 0x19d8000, hostAt = 0x19d9000;
constexpr uint32_t fontAt = 0x1a0cb0, originalDefaults = 0x1d5010;
constexpr uint32_t returnFromDrawing = 0xffff0000;
const OriginalMenuDefinition goldDefinition=[] {
    OriginalMenuDefinition d;d.moduleBytes=0x592b80;
    d.rootTask=d.codeBegin=0x4b4330;d.codeEnd=0x4b9be0;
    d.stateAt=0x7835a0;d.listTable=0x4fb830;d.rootRoutes=0x782880;
    d.createTask=0x2001d0;d.finishTask=0x2003a0;d.yieldField=0x200620;d.nextTask=0x20e150;
    d.graphicsBarrierReturns={0x2b4468,0x2b4568};
    d.soundCommand=0x29d040;d.soundStop=0x29d250;
    d.paletteBegin=0x4b9954;d.paletteEnd=0x4b9a7c;d.paletteAt=0x66bb10;d.paletteBytes=31*960;
    d.dispatch=gold::dispatch;return d;
}();
}

uint8_t* OriginalGoldMenu::pointer(uint32_t address, unsigned count) {
    if (address < memory.size() && count <= memory.size() - address)
        return memory.data() + address;
    if (address >= 0x70000000 && address - 0x70000000 < scratch.size()
        && count <= scratch.size() - (address - 0x70000000))
        return scratch.data() + address - 0x70000000;
    std::ostringstream message;
    message << "Unbound original menu data address " << std::hex << address;
    throw std::runtime_error(message.str());
}

uint64_t OriginalGoldMenu::read(uint32_t address, unsigned count) {
    if (count > 8) throw std::runtime_error("Invalid native scalar read");
    auto bytes = pointer(address, count);
    uint64_t value = 0;
    for (unsigned index = 0; index < count; ++index)
        value |= uint64_t(bytes[index]) << (8 * index);
    return value;
}

void OriginalGoldMenu::markDirty(uint32_t address,unsigned count){
    if(!count||address>=memory.size())return;
    if(count>memory.size()-address)throw std::runtime_error("Original menu write exceeds memory");
    for(unsigned page=address/4096;page<=(address+count-1)/4096;++page)dirtyPages.set(page);
}
uint8_t* OriginalGoldMenu::writable(uint32_t address,unsigned count){
    auto* result=pointer(address,count);markDirty(address,count);return result;
}

void OriginalGoldMenu::write(uint32_t address, uint64_t value, unsigned count) {
    if (count > 8) throw std::runtime_error("Invalid native scalar write");
    auto bytes = writable(address, count);
    for (unsigned index = 0; index < count; ++index)
        bytes[index] = value >> (8 * index);
}

void OriginalGoldMenu::bind(Context& context) {
    context.read = [this](uint32_t address, unsigned count) { return read(address, count); };
    context.write = [this](uint32_t address, uint64_t value, unsigned count) {
        write(address, value, count);
    };
}

std::vector<uint8_t> OriginalGoldMenu::gamePaletteImage() {
    // Execute the original saved-color import loop, including its special
    // character17 duplicate. This is a data service, not UI navigation.
    bool import=true;
    if(definition.palettePrerequisiteBytes){
        const auto count=definition.palettePrerequisiteBytes;
        if(definition.palettePrerequisiteSavedOffset>0x3000||count>0x3000-definition.palettePrerequisiteSavedOffset)
            throw std::runtime_error("Original saved-color prerequisite is outside its saved image");
        import=!std::memcmp(pointer(saveAt+definition.palettePrerequisiteSavedOffset,count),
                            pointer(definition.palettePrerequisiteSourceAt,count),count);
    }
    if(import){
        Context importer;bind(importer);importer.put(definition.paletteCounterRegister,0);importer.pc=definition.paletteBegin;
        unsigned calls=0;
        while(importer.pc!=definition.paletteEnd){
            if(++calls>4096||importer.pc<definition.paletteBegin||importer.pc>definition.paletteEnd||!definition.dispatch(importer))
                throw std::runtime_error("Original saved-color import escaped its source loop");
        }
    }
    const uint32_t at=definition.paletteAt,bytes=definition.paletteBytes;
    std::vector<uint8_t> out(bytes);
    for(unsigned n=0;n<bytes;n+=2){out[n]=memory[at+n+1];out[n+1]=memory[at+n];}
    return out;
}

OriginalGoldMenu::OriginalGoldMenu(std::span<const uint8_t> module,
    std::span<const uint8_t> elf, std::span<const uint8_t> saved,
    std::span<const uint8_t> resident,const OriginalMenuDefinition* originalDefinition,
    std::span<const uint8_t> originalExternalData,uint16_t originalRegion)
    : definition(originalDefinition?*originalDefinition:goldDefinition),memory(32 * 1024 * 1024), scratch(0x4000) {
    if (!definition.dispatch||module.size() != definition.moduleBytes || elf.size() != 572352
        || (!saved.empty() && saved.size() != 0x3000)
        || (!resident.empty() && resident.size() != 81536)
        || (saved.empty() && resident.empty()))
        throw std::runtime_error("Original native menu resources have invalid sizes");
    if(originalExternalData.size()!=definition.externalDataBytes
        ||definition.externalDataAt>memory.size()
        ||definition.externalDataBytes>memory.size()-definition.externalDataAt)
        throw std::runtime_error("Original native menu fixed data has an invalid size");
    if(!originalExternalData.empty()){
        if(!definition.externalDataSHA256)throw std::runtime_error("Original native menu fixed data identity is missing");
        std::array<uint8_t,32> hash{};char text[65];
        crypto_hash_sha256(hash.data(),originalExternalData.data(),originalExternalData.size());
        sodium_bin2hex(text,sizeof(text),hash.data(),hash.size());
        if(std::strcmp(text,definition.externalDataSHA256))throw std::runtime_error("Original native menu fixed data identity differs");
        externalImage.assign(originalExternalData.begin(),originalExternalData.end());
        std::copy(externalImage.begin(),externalImage.end(),memory.begin()+definition.externalDataAt);
    }
    initializeStateIdentity(module,elf,resident);
    std::copy(module.begin(), module.end(), memory.begin() + 0x1f0000);
    std::copy(elf.begin() + 512, elf.end(), memory.begin() + 0x100000);
    std::copy(resident.begin(), resident.end(), memory.begin() + 0x1c8000);
    if (saved.empty())
        std::copy_n(memory.begin() + originalDefaults, 0x3000, memory.begin() + saveAt);
    else
        std::copy(saved.begin(), saved.end(), memory.begin() + saveAt);
    markDirty(saveAt,0x3000);
    bind(task);
    task.put(29, 0x1f00000);
    task.pc = definition.rootTask;
    write(0x19e430, backupAt, 4);
    write(0x19e438, saveAt, 4);
    write(0x19e440, gameAt, 4);
    write(0x19e448, hostAt, 4);
    // Progressive native output, matching the retained original Anthology
    // reference. This makes the original Sharpness row available by default.
    write(hostAt+0x238,2,4);write(hostAt+0x240,640,4);write(hostAt+0x244,448,4);
    write(hostAt+0x248,640,4);write(hostAt+0x24c,448,4);
    write(hostAt+0x254,58,4);write(hostAt+0x258,1,4);write(hostAt+0x25c,1,4);
    write(gameAt+31,2,1);
    // Original resident1CF440/1CF444 restores the persisted AUTO SAVE
    // choice into the runtime gate tested by Gold4B9570.
    write(gameAt+34,read(saveAt+9,1),1);
    if(definition.nativeRegionAt){
        if(originalRegion>12||(originalRegion&1))throw std::runtime_error("Original native menu region is invalid");
        // Alpha3 source24A190 indexes its original region table with this word.
        // Its USA native program002E8E initializes the same word to2.
        write(definition.nativeRegionAt,originalRegion,2);
    }
}

void OriginalGoldMenu::text(Context& context, uint32_t source) {
    TextCommand command;
    command.source = source;
    command.color = read(fontAt + 0x84, 4);
    command.width = read(fontAt + 0x6c, 4);
    command.height = read(fontAt + 0x70, 4);
    command.x = int32_t(read(fontAt + 0x74, 4));
    command.y = int32_t(read(fontAt + 0x78, 4));
    for (unsigned index = 0; index < 4096; ++index) {
        const auto value = uint8_t(read(source + index, 1));
        if (!value) {
            drawOrder.push_back({DrawOrder::Text, unsigned(texts.size())});
            texts.push_back(std::move(command));
            context.put(2, 0);
            return;
        }
        command.shiftJis.push_back(value);
    }
    throw std::runtime_error("Original menu string exceeds source bounds");
}

void OriginalGoldMenu::formattedText(Context& context) {
    const auto source = uint32_t(context.get(4));
    const auto format = reinterpret_cast<const char*>(pointer(source, 256));
    if (!std::memchr(format, 0, 256))
        throw std::runtime_error("Original menu format exceeds source bounds");
    char output[256];
    const auto count = std::snprintf(output, sizeof(output), format, int(context.get(5)));
    if (count < 0 || unsigned(count) >= sizeof(output))
        throw std::runtime_error("Original menu formatted string exceeds its buffer");
    constexpr uint32_t formattedAt = 0x1df0000;
    std::memcpy(writable(formattedAt, count + 1), output, count + 1);
    text(context, formattedAt);
    texts.back().source = source;
}

void OriginalGoldMenu::restoreControllerDefaults(unsigned game, unsigned player) {
    // Original e203 1CD540 copies the eight assignments and two feedback flags.
    if (game >= 9 || player >= 2)
        throw std::runtime_error("Original controller default index is invalid");
    const auto offset = game * 16 + player * 8;
    std::memcpy(writable(saveAt + 16 + offset, 8), pointer(originalDefaults + 16 + offset, 8), 8);
    write(saveAt + 160 + game * 2 + player, read(0x1d50b0 + game * 2 + player, 1), 1);
    write(saveAt + 178 + game * 2 + player, read(0x1d50c2 + game * 2 + player, 1), 1);
}

void OriginalGoldMenu::invoke(Context& context, bool drawing) {
    for (unsigned dispatches = 0; dispatches < 100000; ++dispatches) {
        if (drawing && context.pc == returnFromDrawing) return;
        if (context.pc == definition.soundCommand && read(0x7000112c, 4) == 0x1000) {
            if (!soundTest) throw std::runtime_error("Original sound-test backend is unbound");
            soundTest(int(read(0x70001128, 4)));
        }
        if (context.pc == definition.soundStop && soundTest) soundTest(-1);
        if (definition.dispatch(context)) continue;
        const auto first = uint32_t(context.get(4));
        const auto second = uint32_t(context.get(5));
        if(context.pc==definition.yieldField){
            if(drawing)throw std::runtime_error("Original drawing callback yielded unexpectedly");
            context.pc=uint32_t(context.get(31));
            // A completed graphics barrier continues within the same menu
            // field. Ordinary original scheduler yields end this field.
            if(std::find(definition.graphicsBarrierReturns.begin(),definition.graphicsBarrierReturns.end(),context.pc)
                !=definition.graphicsBarrierReturns.end()){write(definition.graphicsReadyAt,0,1);continue;}
            return;
        }
        if(context.pc==definition.createTask){
            if(read(0x70001100,4)!=definition.nextTask)throw std::runtime_error("Original menu scheduled an unexpected next task");
            context.pc=uint32_t(context.get(31));continue;
        }
        if(context.pc==definition.finishTask){completed=true;return;}
        switch (context.pc) {
        case 0x1189c8: {
            const auto count = uint32_t(context.get(6));
            const int result = std::memcmp(pointer(first, count), pointer(second, count), count);
            context.put(2, Context::sign32(uint32_t(result)));
            break;
        }
        case 0x118a60: {
            const auto count = uint32_t(context.get(6));
            std::memmove(writable(first, count), pointer(second, count), count);
            context.put(2, first);
            break;
        }
        case 0x14a980:
            write(hostAt + 1208, first, 4);
            break;
        case 0x150250:
            write(fontAt + 0x6c, first, 4);
            write(fontAt + 0x70, second, 4);
            break;
        case 0x150270:
            write(fontAt + 0x74, first, 4);
            write(fontAt + 0x78, second, 4);
            break;
        case 0x150290:
            write(fontAt + 0x84, first, 4);
            write(fontAt + 0x8c, (read(fontAt + 0x8c, 4) & 0xffffffu) | (first & 0xff000000u), 4);
            break;
        case 0x150340:
            text(context, first);
            break;
        case 0x1507b0:
            formattedText(context);
            break;
        case 0x14aee0:
            if (first >= 16) throw std::runtime_error("Original controller icon index is invalid");
            drawOrder.push_back({DrawOrder::Icon, unsigned(icons.size())});
            icons.push_back({first, int(second), int(context.get(6)),
                             int(context.get(7)), int(context.get(8))});
            break;
        case 0x14a450:
            drawOrder.push_back({DrawOrder::Rectangle, unsigned(rectangles.size())});
            rectangles.push_back({uint32_t(context.get(9)), int(first), int(second),
                                  int(context.get(7)), int(context.get(8))});
            break;
        case 0x14a990:
            write(hostAt + 1220, first != 0, 1);
            write(hostAt + 1221, first, 1);
            write(hostAt + 1222, 0, 1);
            write(hostAt + 1223, second, 1);
            break;
        case 0x14b610:
        case 0x14b630:
            write(gameAt + 30, context.pc == 0x14b610, 1);
            break;
        case 0x14b3a0:
        case 0x14b3e0:
        case 0x14b420:
        case 0x14b460:
            if (!sound) throw std::runtime_error("Original menu sound backend is unbound");
            sound(context.pc);
            break;
        case 0x155780:
        case 0x155a90:
        case 0x155ac0:
        case 0x155f40:
        case 0x156730:
            if (!soundSettings) throw std::runtime_error("Original menu sound settings backend is unbound");
            soundSettings(context.pc, first, second);
            break;
        case 0x1cba50:
            if(first>=2||!vibration)throw std::runtime_error("Original controller feedback backend is unbound");
            // Original e203 pattern1D4F2C, interpreted by original14BF90:
            // two field counts, then the large motor's eight-bit intensity.
            vibration(first,std::min<uint64_t>(180,read(0x1d4f2c,4)),
                      std::min<uint64_t>(180,read(0x1d4f30,4)),read(0x1d4f34,4)&255);
            break;
        case 0x1cd540:
            restoreControllerDefaults(first, second);
            break;
        case 0x1cd600:
            std::memcpy(writable(saveAt + 6, 3), pointer(originalDefaults + 6, 3), 3);
            break;
        case 0x1cd620:
            std::memcpy(writable(saveAt, 6), pointer(originalDefaults, 6), 6);
            break;
        case 0x1cd640: {
            if (first >= 8) {
                context.put(2, 0);
                break;
            }
            const auto target = read(0x1dbe00 + first * 4, 4);
            uint32_t offset;
            switch (target) {
            case 0x1cd668: offset = 0x2000; break;
            case 0x1cd680: offset = 0x21a0; break;
            case 0x1cd698: offset = 0x2480; break;
            case 0x1cd6b0: offset = 0x2840; break;
            case 0x1cd6c8: offset = 0x2d00; break;
            case 0x1cd6e0: context.put(2, 0); context.pc = uint32_t(context.get(31)); continue;
            default: throw std::runtime_error("Original default palette branch differs");
            }
            context.put(2, originalDefaults + offset + second * 32);
            break;
        }
        case 0x1cd840: {
            if (first < 1 || first > 4)
                throw std::runtime_error("Original save request mode differs");
            if (!storage) throw std::runtime_error("Original native save backend is unbound");
            std::vector<uint8_t> image(memory.begin() + saveAt, memory.begin() + saveAt + 0x3000);
            // The original LOAD row requests mode 1; SAVE requests mode 2.
            const bool success = storage(first == 1, image);
            storageStatus = success ? (first == 1 ? "LOAD COMPLETE" : "SAVE COMPLETE") : "SAVE/LOAD FAILED";
            if (success) {
                markDirty(saveAt,image.size());
                std::copy(image.begin(), image.end(), memory.begin() + saveAt);
                write(gameAt + 34, image[9], 1);
            }
            // Original4B8F30:0completes/copies the saved-image backup;
            // -1cancels/fails (and rolls back a failed AUTO SAVE setup).
            // Positive values are still pending, never a success result.
            write(gameAt + 35, success ? 0 : 255, 1);
            break;
        }
        case 0x1cd8e0:
            context.put(2, Context::sign8(uint8_t(read(gameAt + 35, 1))));
            break;
        default: {
            std::ostringstream message;
            message << "Unbound original menu service " << std::hex << context.pc
                    << " from " << uint32_t(context.get(31) - 8)
                    << " args " << first << ' ' << second;
            throw std::runtime_error(message.str());
        }
        }
        context.pc = uint32_t(context.get(31));
    }
    throw std::runtime_error("Original menu exceeded its native frame dispatch limit");
}

void OriginalGoldMenu::frame(uint16_t held, uint16_t pulse, uint16_t confirm,
                             uint16_t held2, uint16_t pulse2, uint16_t confirm2,
                             uint16_t rawHeld,uint16_t rawHeld2) {
    if (completed) return;
    // Acknowledge the completed original list at the next native field.
    if(read(definition.graphicsReadyAt,1)==255)write(definition.graphicsReadyAt,0,1);
    const uint32_t inputs=uint32_t(int64_t(definition.nativeRamBase)+definition.inputDisplacement);
    const std::array<uint16_t,2> heldPlayers{held,held2},pulsePlayers{pulse,pulse2},confirmPlayers{confirm,confirm2};
    const std::array<uint16_t,2> rawPlayers{rawHeld,rawHeld2};
    uint16_t edges=0;
    for(unsigned player=0;player<2;++player){
        const auto pressed=uint16_t(heldPlayers[player]&~previousHeld[player]);
        write(inputs+player*2,heldPlayers[player],2);
        write(inputs+4+player*2,pressed,2);
        write(inputs+8+player*2,pulsePlayers[player],2);
        write(inputs+16+player*2,confirmPlayers[player],2);
        previousHeld[player]=heldPlayers[player];edges|=pressed;
        // LUI 1A / ADDIU E6A0 uses a signed low half: original base19E6A0.
        write(0x19e6a0+player*92+8,rawPlayers[player],2);
        write(0x19e6a0+player*92+16,rawPlayers[player]&~previousRawHeld[player],2);
        previousRawHeld[player]=rawPlayers[player];
    }
    held|=held2;pulse|=pulse2;confirm|=confirm2;
    if (read(0x1de0000, 1) && read(definition.stateAt, 1) == 1
        && read(definition.stateAt+1, 1) == 0 && confirm) {
        const auto selected = read(definition.stateAt+4, 1);
        if (selected == 5) entryModifier = definition.hiddenEntryModifiers[0];
        if (selected == 6 || (selected == 7 && definition.hasColorEditRoute))
            entryModifier = definition.hiddenEntryModifiers[selected-5];
    }
    held |= entryModifier;
    write(inputs+20, held, 2);
    write(inputs+22, edges, 2);
    write(inputs+24, pulse, 2);
    write(inputs+26, confirm, 2);
    texts.clear();
    icons.clear();
    rectangles.clear();
    drawOrder.clear();
    invoke(task, false);
    if (read(definition.stateAt+1, 1) && read(definition.stateAt+2, 1)) entryModifier = 0;
    const auto callback = uint32_t(read(hostAt + 1208, 4));
    if (callback && !completed) {
        Context drawing;
        bind(drawing);
        drawing.put(29, 0x1e00000);
        drawing.put(31, returnFromDrawing);
        drawing.pc = callback;
        invoke(drawing, true);
    }
}

void OriginalGoldMenu::enableAllOptions() {
    // Keep the original renderer and native subpage tasks. Make their hidden
    // entry routes explicit in the original root list using original strings.
    const uint32_t lists = definition.listTable;
    constexpr uint32_t rootList = 0x1de1000;
    const auto original = uint32_t(read(lists + 4, 4));
    std::memcpy(writable(rootList, 5 * 12), pointer(original, 5 * 12), 5 * 12);
    const unsigned hiddenCount=definition.hasColorEditRoute?3:2;
    for (unsigned index = 0; index < hiddenCount; ++index) {
        const auto descriptor = uint32_t(read(lists + definition.hiddenRootLists[index] * 4, 4));
        const auto destination = rootList + (5 + index) * 12;
        std::memcpy(writable(destination, 12), pointer(descriptor, 12), 12);
        write(destination, 5 + index, 2);
        write(destination + 2, 1, 2);
        write(destination + 4, 140, 2);
        write(destination + 6, 280 + index * 20, 2);
    }
    const unsigned exitIndex=5+hiddenCount;
    std::memcpy(writable(rootList + exitIndex * 12, 12), pointer(original + 5 * 12, 12), 12);
    write(rootList + exitIndex * 12, 0x80|exitIndex, 2);
    write(rootList + exitIndex * 12 + 6, 180+exitIndex*20, 2);
    write(lists + 4, rootList, 4);
    const unsigned sourceRoutes[]={0,1,2,3,4,0,0,definition.hasColorEditRoute?3u:5u,5};
    for (unsigned index = 0; index <= exitIndex; ++index)
        write(0x1de2880 + index * 4,read(definition.rootRoutes+sourceRoutes[index]*4,4),4);
    write(saveAt + 0xdc, read(saveAt + 0xdc, 1) | 15, 1);
    write(0x1de0000, 1, 1);
}

std::span<const uint8_t> OriginalGoldMenu::saveImage() const {
    return {memory.data() + saveAt, 0x3000};
}

std::span<const uint8_t> OriginalGoldMenu::state() const {
    return {memory.data() + definition.stateAt, 16};
}

ColorPreviewData OriginalGoldMenu::colorPreviewData() const {
    ColorPreviewData out;
    if(!definition.hasColorEditRoute)return out;
    const auto state=definition.stateAt;
    if(memory[state+1]!=4||(memory[state+2]!=4&&memory[state+2]!=5))return out;
    out.active=true;out.character=memory[state+7];out.color=memory[state+11];out.sample=memory[state+10];
    out.fieldReady=memory[definition.graphicsReadyAt];out.actor={memory.data()+definition.colorActorAt,0x200};out.palette={memory.data()+definition.colorPaletteAt,96};
    for(unsigned n=0;n<4;++n)out.packetEnd|=uint32_t(scratch[0x1108+n])<<(n*8);
    for(auto base:definition.colorPacketBases)
        if(out.packetEnd>=base&&out.packetEnd<=base+0x2000){out.packetBase=base;break;}
    if(out.packetBase)out.objects={memory.data()+out.packetBase,out.packetEnd-out.packetBase};
    return out;
}
}
