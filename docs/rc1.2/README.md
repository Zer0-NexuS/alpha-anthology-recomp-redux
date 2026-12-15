# RC 1.2 visual verification

The captures use the same native game and scene code as the Windows x64 release. The comparison panels use the same controller inputs in both versions.

## Super Gem Fighter Mini Mix

The original 4:3 intro colors and video pages were restored. The title switches to 16:9 at field 4389, when the title sequence begins. 256 shared intro captures matched a separate 4:3 run pixel for pixel. [Watch the title transition](gem-fighter-title-transition.mp4?raw=1).

![Gem Fighter before and after, then the widescreen title](gem-fighter-intro-4k.png)

All eight stages were played to their left, center, and right stops. The captures below show the 512 × 224 native viewport presented at 16:9. Both fighters walk and throw across the expanded playfield at their original sprite scale. The timer stays centered and the gem gauges follow the outside edges. Character select, the VS wipe, Continue, Game Over and rankings were also checked.

![Eight Gem Fighter arenas at left, center and right camera stops](gem-fighter-eight-stages.webp)

The audit checked the parallax and camera table, actor and throw bounds, object culling and HUD placement in the [Pocket Fighter widescreen source](https://github.com/tmcleroy/cps2recomp/blob/main/games/pocket_fighter/src/widescreen.cpp). The reviewed upstream file was preserved in this source tree.

## HYPER Street Fighter Alpha MAX

The top health bars use the Saturn Alpha 3 MAX-style gradients. P1 fades from green to yellow and P2 from cyan to yellow. At full health each bar is 208 native pixels in 16:9 and 144 in 4:3. The pictures also show both players after taking damage, with the timer centered. The A-, X- and V-ISM power meter checks passed.

![HYPER MAX health bars before and after, with full and partial health](hyper-max-bars-4k.png)
