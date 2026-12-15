#include "original_upper.h"
#include "original_upper_menu.h"
#include "original_upper_frame_identity182.h"
namespace alpha::native_options {
const OriginalMenuDefinition& upperMenuDefinition(){
 static const OriginalMenuDefinition definition=[] {
  OriginalMenuDefinition d;d.moduleBytes=0x7b0180;
  d.rootTask=d.codeBegin=0x5f22e0;d.codeEnd=0x5f8020;
  d.stateAt=0x9a0b30;d.listTable=0x626550;d.rootRoutes=0x9a0000;
  d.createTask=0x222ce0;d.finishTask=0x222eb0;d.yieldField=0x223130;d.nextTask=0x23d950;
  d.graphicsBarrierReturns={0x2b5aa8,0x2b5ba8};
  d.soundCommand=0x2be510;d.soundStop=0x2be750;
  d.nativeRamBase=0xa08000;d.inputDisplacement=-0x3e00;d.graphicsReadyAt=0xa08095;
  d.nativeRegionAt=0xa08090;
  d.colorActorAt=0xa08400;d.colorPaletteAt=0xa2c000;d.colorPacketBases={0xa10000,0xa12000};
  // The signed character offsets include two native extra palettes before
  // the common header. Preserve this complete original data span.
  d.paletteBegin=0x5f7da4;d.paletteEnd=0x5f7e84;d.paletteAt=0x6f6b30;d.paletteBytes=0x8750;
  d.paletteCounterRegister=23;
  d.externalDataAt=0xb04000;d.externalDataBytes=originalUpperFrameData.bytes;
  d.externalDataSHA256=originalUpperFrameData.sha256;
  d.hiddenRootLists={39,41,129};d.dispatch=upper::dispatch;return d;
 }();return definition;
}
}
