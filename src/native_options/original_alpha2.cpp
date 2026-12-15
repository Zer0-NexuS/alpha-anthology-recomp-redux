#include "original_alpha2.h"
#include "original_alpha2_menu.h"

namespace alpha::native_options {
const OriginalMenuDefinition& alpha2MenuDefinition(){
    static const OriginalMenuDefinition definition=[] {
        OriginalMenuDefinition d;d.moduleBytes=0x584d00;
        d.rootTask=d.codeBegin=0x4ccf20;d.codeEnd=0x4d28b0;
        d.stateAt=0x775710;d.listTable=0x4efe80;d.rootRoutes=0x774be0;
        d.createTask=0x233d70;d.finishTask=0x233f40;d.yieldField=0x2341c0;d.nextTask=0x241e00;
        d.graphicsBarrierReturns={0x4aeaa8,0x4aeba8};
        d.soundCommand=0x496bf0;d.soundStop=0x496e00;
        d.paletteBegin=0x4d2624;d.paletteEnd=0x4d274c;d.paletteAt=0x631000;d.paletteBytes=24*960;
        d.dispatch=alpha2::dispatch;return d;
    }();
    return definition;
}
}
