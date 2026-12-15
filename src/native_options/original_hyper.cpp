#include "original_hyper.h"
#include "original_hyper_menu.h"
#include "original_hyper_frame_identity183.h"
#include "../hyper_palette_contract183.h"
namespace alpha::native_options {
const OriginalMenuDefinition& hyperMenuDefinition(){
 static const OriginalMenuDefinition definition=[] {
  OriginalMenuDefinition d;d.moduleBytes=9925120;
  d.rootTask=d.codeBegin=0x214ab0;d.codeEnd=0x219140;
  d.stateAt=0xb67230;d.listTable=0x5b0e60;d.rootRoutes=0xb67100;
  d.createTask=0x22f660;d.finishTask=0x22f830;d.yieldField=0x22fab0;d.nextTask=0x2526e0;
  d.soundCommand=0x576f50;d.soundStop=0x577190;
  d.nativeRamBase=0xb88000;d.inputDisplacement=-0x3e00;d.graphicsReadyAt=0xb88095;
  d.nativeRegionAt=0xb88090;
  d.colorActorAt=0xb88400;d.colorPaletteAt=0xbac000;d.colorPacketBases={0xb90000,0xb92000};
  d.externalDataAt=0xc84000;d.externalDataBytes=originalHyperFrameData.bytes;
  d.externalDataSHA256=originalHyperFrameData.sha256;
  d.hiddenRootLists={33,35,123};d.hasColorEditRoute=false;d.dispatch=hyper::dispatch;
  d.paletteBegin=0x218ee4;d.paletteEnd=0x219120;d.paletteAt=0x6454e0;d.paletteBytes=0x11800;
  d.paletteMutableOffsets=hyperPaletteOffsets183;d.paletteMutableBytes=30;
  d.paletteCounterRegister=19;
  // Preserve original218EBC..218EDC, including its conditional skip.
  d.palettePrerequisiteSavedOffset=0x1fcc;d.palettePrerequisiteSourceAt=0x5af560;d.palettePrerequisiteBytes=16;
  return d;
 }();return definition;
}
}
