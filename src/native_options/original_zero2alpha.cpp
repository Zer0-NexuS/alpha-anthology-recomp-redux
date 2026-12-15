#include "original_zero2alpha.h"
#include "original_zero2alpha_menu.h"
namespace alpha::native_options {
const OriginalMenuDefinition& zero2alphaMenuDefinition(){
    static const OriginalMenuDefinition definition=[] {
        OriginalMenuDefinition d;d.moduleBytes=0x58ce80;
        d.rootTask=d.codeBegin=0x4eaeb0;d.codeEnd=0x4f0820;
        d.stateAt=0x77d8b0;d.listTable=0x50d8e0;d.rootRoutes=0x77cd60;
        d.createTask=0x226f00;d.finishTask=0x2270d0;d.yieldField=0x227350;d.nextTask=0x235e30;
        d.graphicsBarrierReturns={0x2df828,0x2df928};
        d.soundCommand=0x2c9180;d.soundStop=0x2c9390;
        d.paletteBegin=0x4f0594;d.paletteEnd=0x4f06bc;d.paletteAt=0x675750;d.paletteBytes=30*960;
        d.dispatch=zero2alpha::dispatch;return d;
    }();
    return definition;
}
}
