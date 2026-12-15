# Native screen policy

The shared native scene model applies to every Anthology title. MAX has a separate PSP adaptation. The Game Boy versions have no widescreen applicability; their requested portable RetroArch integration is queued separately.

| Games | Widescreen pipeline | Current scope |
| --- | --- | --- |
| Alpha, Alpha 2, Zero 2 Alpha, Alpha 2 Gold, Alpha 3, Alpha 3 Upper, HYPER, Gem Fighter | Anthology native 512x224 scene composition | Four arcade prototypes integrated; remaining game profiles and all-stage/menu art acceptance are open |
| Alpha 3 MAX | Dedicated PSP code and supplied a3mx reference | Original Normal/Wide handling remains active until the separate true-widescreen adaptation is integrated |
| GBC Alpha, GBA Alpha 3 | Not applicable | Carousel cards; portable RetroArch, LCD3x and integer scaling queued |

CPS-2 source pixels have aspect 7:9. The original 384x224 raster therefore presents at 4:3; expanding only the native width to 512 gives 16:9: (384/224)*(7/9)=4/3; (512/224)*(7/9)=16/9. The stage stays 224 lines high in both modes. At 1920x1080, horizontal scale is 15/4 and vertical scale 135/28. These match authentic 4:3's source-pixel scales at that output, preserving sprite and background proportions. The game still operates on its original integer coordinates; no internal resize or bilinear stage is added. Square integer-pixel mode remains separate.

Native widescreen draws 64 extra native pixel columns on each side. Alpha 3, Upper, HYPER and Gold now also play in the complete 512-column arena: original player clamps, held-pair/throw clamps and object visibility/lifetime tests use the widened boundaries. Camera tracking stays inside the measured stage ends; far-plane composition uses that tracking range. This changes arena width, not movement speed, attack reach or the original combat pushback-distance thresholds. The implementation replaces fingerprinted recovered instructions and continues through compiled guest code. It does not move players after a frame or reinterpret missing instructions.

The display selector applies the chosen gameplay rules on the next simulation tick: Wide selects 512 columns; authentic 4:3 and integer-pixel modes select the original 384-column rules. Both paused views remain available without advancing simulation. Non-HUD objects share the native view transform. The original HUD grid stays centered at x=64 with its original Y coordinates; portraits, names, bars and timer retain their relative placement. Moving super meters outward remains a separate parked task. No vertical padding, reflected rows or extra rows outside the original stage height are used. Complete per-stage art coverage, menus, every character/move and original PS2 visual parity remain open acceptance gates.

Normal2x replicates source pixels exactly before final nearest sampling. Original/authentic and wide views both apply the same hardware pixel aspect. Bilinear output filtering is user-controlled only. Internal bilinear stays disabled.

The earlier 480x270 canvas incorrectly introduced 23-line top/bottom margins. A diagnostic expansion beyond those margins exposed wrapped map artwork. It was discarded in favor of the correct horizontal-only 512x224 layout. PA008 also accidentally disabled the retained compositor when MAX's temporary screen handling was applied too broadly; PA009 revision 1 was withdrawn before delivery. Corrected PA009 must pass the new scene geometry and pixel/state/audio checks before delivery.

The file-only ALPHAUI3 envelope stores original 384x224 and native-wide 512x224 paused pictures. Deterministic ALPHAST1 schema 6 additionally stores the active arena rules. Earlier game schemas and ALPHAUI1/UI2 presentation files remain readable; legacy games start with original arena rules until the frontend applies the selected mode at the next tick. Saves restore transactionally; malformed arena values are rejected without changing the live match.

The source-37 restoration records describe rendering with original gameplay walls. Current gameplay evidence is `evidence/full_width_gameplay.json`: 64 player-clamp and 32 held-pair cases per game, original/wide pushback-distance checks, input-driven travel beyond both old boundaries, attacks and throws in both added regions, projectile traversal and expiry, cold/replay checks and 2,400 power-on frames per game. These are prototype acceptance traces, not all-content completion.

The four actual frontends each pass 3,600 frames, 22 video cases, three independently checked arena-mode transitions, four pause cases, file/cold saves and malformed-state rejection. All 8,294,400 pixels across their 1080p captures match unblended native texels through Normal2x/nearest, with zero vertical padding. Windows runtime and physical hardware performance remain unverified.

Gold's corner attack trace exposed a recovery-optimizer alias: some callback cells were already relocated into native order, while shared readers still exchanged their halves. `tools/verify_gold_dispatch.py` verifies 998 such cells against bounded original PS2 loads and exports three fingerprinted readers. The native repair acts only on those exact cells; 95,808 cell/reader/CCR cases pass. Original-order cells retain their original path. No invalid-PC fallback is installed.
