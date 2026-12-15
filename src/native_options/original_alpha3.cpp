#include "original_alpha3.h"
#include "original_alpha3_menu.h"
#include "original_alpha3_frame_identity181.h"
namespace alpha::native_options {
const OriginalMenuDefinition& alpha3MenuDefinition(){
    static const OriginalMenuDefinition definition=[] {
        OriginalMenuDefinition d;d.moduleBytes=0x69c700;
        d.rootTask=d.codeBegin=0x573e20;d.codeEnd=0x57a3f0;
        d.stateAt=0x88d0f0;d.listTable=0x59dc60;d.rootRoutes=0x88c580;
        d.createTask=0x21f710;d.finishTask=0x21f8e0;d.yieldField=0x21fb60;d.nextTask=0x237dd0;
        d.graphicsBarrierReturns={0x279598,0x279698};
        d.soundCommand=0x281e50;d.soundStop=0x282090;
        d.paletteBegin=0x579e08;d.paletteEnd=0x57a250;d.paletteAt=0x641230;d.paletteBytes=0x6940;
        d.paletteCounterRegister=29; // Original loop initializes its SP+A8 index.
        d.nativeRamBase=0x908000;d.nativeRegionAt=0x908090;d.inputDisplacement=-0x4000;d.graphicsReadyAt=0x908095;
        d.colorActorAt=0x908400;d.colorPaletteAt=0x92c000;d.colorPacketBases={0x910000,0x912000};
        d.externalDataAt=0xa04000;d.externalDataBytes=originalAlpha3FrameData.bytes;
        d.externalDataSHA256=originalAlpha3FrameData.sha256;
        d.hiddenRootLists={39,41,129};d.dispatch=alpha3::dispatch;return d;
    }();
    return definition;
}
}
