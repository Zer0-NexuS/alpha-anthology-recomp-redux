#include "original_gemfighter.h"
#include "original_gemfighter_menu.h"
namespace alpha::native_options {
namespace {
constexpr std::array<uint32_t,12> paletteOffsets{
    0,640,1280,1920,2560,3200,3840,4480,5120,5760,6400,7040};
}
const OriginalMenuDefinition& gemfighterMenuDefinition(){
    static const OriginalMenuDefinition definition=[] {
        OriginalMenuDefinition d;d.moduleBytes=4570880;
        d.rootTask=d.codeBegin=0x41a180;d.codeEnd=0x41fa00;
        d.stateAt=0x64c8d0;d.listTable=0x43b660;d.rootRoutes=0x64bd20;
        d.createTask=0x2281f0;d.finishTask=0x2283c0;d.yieldField=0x228640;d.nextTask=0x2c27d0;
        d.graphicsBarrierReturns={0x22f688,0x22f788};
        d.soundCommand=0x21ed20;d.soundStop=0x21ef00;
        d.nativeRamBase=0x668000;d.nativeRegionAt=0x668110;d.inputDisplacement=-0x2cd0;d.graphicsReadyAt=0x668115;
        d.colorActorAt=0x668400;d.colorPaletteAt=0x68c000;d.colorPacketBases={0x670000,0x672000};
        d.paletteBegin=0x41f924;d.paletteEnd=0x41f9cc;d.paletteAt=0x541540;d.paletteBytes=12*640;
        d.paletteMutableOffsets=paletteOffsets;d.paletteMutableBytes=30;d.paletteCounterRegister=21;
        d.hiddenRootLists={36,38,126};d.hiddenEntryModifiers={0x4000,0x2000,0x2000};
        d.hasColorEditRoute=true;d.dispatch=gemfighter::dispatch;
        return d;
    }();return definition;
}
}
