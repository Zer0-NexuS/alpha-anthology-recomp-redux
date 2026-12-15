#pragma once
#include "original_context.h"
#include <span>
#include <string>
#include <vector>
#include <bitset>

namespace alpha::native_options {

enum class OriginalMenuTitle { Gold, Alpha2, Zero2Alpha, Alpha, Alpha3, Upper, Hyper, GemFighter };
inline OriginalMenuTitle originalMenuTitle(bool alpha2,bool zero2alpha){
    if(alpha2&&zero2alpha)throw std::runtime_error("Conflicting original menu title");
    return zero2alpha?OriginalMenuTitle::Zero2Alpha:alpha2?OriginalMenuTitle::Alpha2:OriginalMenuTitle::Gold;
}

struct TextCommand {
    uint32_t source = 0;
    uint32_t color = 0;
    int x = 0, y = 0, width = 0, height = 0;
    std::vector<uint8_t> shiftJis;
};

struct IconCommand {
    unsigned index = 0;
    int x = 0, y = 0, width = 0, height = 0;
};

struct RectangleCommand {
    uint32_t color = 0;
    int x = 0, y = 0, width = 0, height = 0;
};

struct DrawOrder {
    enum Kind { Text, Icon, Rectangle } kind;
    unsigned index;
};

struct ColorPreviewData {
    bool active=false;
    unsigned character=0,color=0,sample=0;
    uint8_t fieldReady=0;
    uint32_t packetBase=0,packetEnd=0;
    std::span<const uint8_t> actor,palette,objects;
};

// Original per-title addresses remain explicit; only platform services are
// shared. The dispatch points to statically compiled original source.
struct OriginalMenuDefinition {
    unsigned moduleBytes=0;
    uint32_t rootTask=0,codeBegin=0,codeEnd=0,stateAt=0,listTable=0,rootRoutes=0;
    uint32_t createTask=0,finishTask=0,yieldField=0,nextTask=0;
    std::array<uint32_t,2> graphicsBarrierReturns{};
    uint32_t soundCommand=0,soundStop=0;
    uint32_t paletteBegin=0,paletteEnd=0,paletteAt=0,paletteBytes=0;
    std::span<const uint32_t> paletteMutableOffsets{};
    unsigned paletteMutableBytes=0;
    uint32_t palettePrerequisiteSavedOffset=0,palettePrerequisiteSourceAt=0,palettePrerequisiteBytes=0;
    uint32_t nativeRamBase=0x808000;
    uint32_t nativeRegionAt=0; // Region word read by source-owned DEFAULT tables.
    int32_t inputDisplacement=-0x2a00;
    uint32_t graphicsReadyAt=0x808095;
    uint32_t colorActorAt=0x808400,colorPaletteAt=0x82c000;
    std::array<uint32_t,2> colorPacketBases{0x810000,0x812000};
    unsigned paletteCounterRegister=21;
    std::array<unsigned,3> hiddenRootLists{36,38,126};
    std::array<uint16_t,3> hiddenEntryModifiers{0x4000,0x400,0x400};
    bool hasColorEditRoute=true;
    uint32_t externalDataAt=0,externalDataBytes=0;
    const char* externalDataSHA256=nullptr;
    bool (*dispatch)(Context&)=nullptr;
};

class OriginalGoldMenu {
    OriginalMenuDefinition definition;
    std::vector<uint8_t> memory, scratch;
    std::vector<uint8_t> originalImage;
    std::vector<uint8_t> externalImage;
    std::array<uint8_t,32> sourceIdentity{};
    std::bitset<8192> dirtyPages;
    Context task;
    bool completed = false;
    uint16_t entryModifier = 0;
    std::array<uint16_t,2> previousHeld{};
    std::array<uint16_t,2> previousRawHeld{};
    uint8_t* pointer(uint32_t, unsigned);
    uint8_t* writable(uint32_t, unsigned);
    void markDirty(uint32_t,unsigned);
    void initializeStateIdentity(std::span<const uint8_t>,std::span<const uint8_t>,std::span<const uint8_t>);
    uint64_t read(uint32_t, unsigned);
    void write(uint32_t, uint64_t, unsigned);
    void bind(Context&);
    void invoke(Context&, bool drawing);
    void text(Context&, uint32_t);
    void formattedText(Context&);
    void restoreControllerDefaults(unsigned game, unsigned player);

public:
    std::vector<TextCommand> texts;
    std::vector<IconCommand> icons;
    std::vector<RectangleCommand> rectangles;
    std::vector<DrawOrder> drawOrder;
    std::string storageStatus;
    std::function<void(uint32_t)> sound;
    std::function<void(uint32_t, uint32_t, uint32_t)> soundSettings;
    std::function<void(int)> soundTest;
    std::function<void(unsigned,unsigned,unsigned,unsigned)> vibration;
    std::function<bool(bool loading, std::span<uint8_t>)> storage;
    OriginalGoldMenu(std::span<const uint8_t> originalModule,
                     std::span<const uint8_t> originalElf,
                     std::span<const uint8_t> saveImage,
                     std::span<const uint8_t> originalResident = {},
                     const OriginalMenuDefinition* originalDefinition = nullptr,
                     std::span<const uint8_t> originalExternalData = {},
                     uint16_t originalRegion = 2);
    OriginalGoldMenu(const OriginalGoldMenu&) = delete;
    OriginalGoldMenu& operator=(const OriginalGoldMenu&) = delete;
    void frame(uint16_t held, uint16_t pulse, uint16_t confirm,
               uint16_t held2=0, uint16_t pulse2=0, uint16_t confirm2=0,
               uint16_t rawHeld=0, uint16_t rawHeld2=0);
    void enableAllOptions();
    bool finished() const { return completed; }
    std::span<const uint8_t> saveImage() const;
    std::span<const uint8_t> state() const;
    ColorPreviewData colorPreviewData() const;
    std::vector<uint8_t> gamePaletteImage();
    std::vector<uint8_t> snapshot() const;
    void restoreSnapshot(std::span<const uint8_t>);
};

}
