#include "original_alpha.h"
#include "original_alpha_menu.h"
namespace alpha::native_options {
const OriginalMenuDefinition& alphaMenuDefinition(){
    static const OriginalMenuDefinition definition=[] {
        OriginalMenuDefinition d;d.moduleBytes=0x31da00;
        d.rootTask=d.codeBegin=0x3d3c30;d.codeEnd=0x3d9390;
        d.stateAt=0x50e3f0;d.listTable=0x3ef450;d.rootRoutes=0x50d840;
        d.createTask=0x1f3390;d.finishTask=0x1f36e0;d.yieldField=0x1f3f30;d.nextTask=0x21a600;
        d.graphicsBarrierReturns={0x20b998,0x20ba98};
        d.soundCommand=0x1ff4d0;d.soundStop=0x1ff6b0;
        d.paletteBegin=0x3d9200;d.paletteEnd=0x3d929c;d.paletteAt=0x4948d0;d.paletteBytes=13*1024;
        d.nativeRamBase=0x608000;d.inputDisplacement=-0x3800;d.graphicsReadyAt=0x608069;
        d.colorActorAt=0x608200;d.colorPaletteAt=0x634000;d.colorPacketBases={0x610000,0x612000};
        d.paletteCounterRegister=20;d.hiddenRootLists={36,38,128};
        d.dispatch=alpha1::dispatch;return d;
    }();
    return definition;
}
}
