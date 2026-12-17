> The current service-menu correction and build identities are in [the 17 December verification record](QA_2026_12_17_MIX_SERVICE_MENU.md). This document records an earlier candidate.

> The later MIX gameplay crash is corrected in [the gameplay hotfix record](QA_2026_12_16_MIX_GAMEPLAY_HOTFIX.md). This earlier record describes the preceding candidate.

# RC 1.2.3 MIX and HYPER MAX regression candidate

This candidate follows Git commit `2ed9d10f5cdee225133b1ec5a20a7941c60b584d`.

| Artifact | SHA-256 |
| --- | --- |
| Windows AlphaAnthology.exe | `8473999b2034aff6f58f0c2557eb3b83152a9516ead239b543624aa0738c4c9a` |
| Native collection core | `a1ffe24d3818220716e3d435bed2c27fa951ba105ab495d952c0115114a551e8` |
| Combined native regression producer | `868c6eef200526c001935fb4c47f5b5dcd4bbd0870ec8e1e704d80810744fcac` |

## Repairs

The supplied MIX log stopped at tick 1590, native PC `03B5BA`, opcode `4A2E`. Its original five-entry state callback table also references `03B5E8`; both entries were absent from the former native generation. They are now explicit entry points. Broader recursive discovery pins 3,411 verified original callback targets. The generator rejects stale output, omitted callbacks and interpreter calls. Original program bytes remain unchanged.

HYPER MAX's native versus record list previously stopped before the four added fighters. It now shows Eagle, Maki, Yun and Ingrid. Yun and Ingrid use two free entries inside each original forty-slot counter bank; their former indices could address the adjacent player's records. The original save format, other characters and counter saturation remain intact.

Fighter palettes from the base atlas and the added fighter atlas stay in the world pass when an airborne sprite reaches the upper HUD. Palette-30 ROUND/KO aliases retain their original panel placement. An overly broad intermediate classifier was rejected after before/after inspection; it is absent from this candidate.

The HYPER MAX object renderer now visits only the latched objects that can intersect a raster row. Original object order and fallback paths remain intact. Latches, reset, Y-offset changes and state load invalidate the derived index. It is excluded from serialized state. Isolated development-host measurements reduced mean entering-transition rendering cost by about 8-10% for an original fighter and Eagle; these are not Windows FPS measurements.

## Verification

- MIX: execute both formerly missing callbacks; run 12,000 cold/title/attract fields; capture all 28 retained stages at center, both ends and both jump poses. All 150 frames match the earlier passing MIX replay, with zero main or sound interpreter fallback.
- HYPER MAX: 108 native record-counter/save-load cases; sixteen actual post-VS result routes covering four added fighters, both sides and both aspect modes.
- HYPER MAX: sixteen paired controller replays preserve every drawn pixel, every audio/effect buffer and sampled saved-state bytes with the row index enabled or disabled. Both outer walls, full jumps, attacks, KO, results and load are exercised.
- HYPER MAX: all 37 names retain their native ink. Eight KO/timeout, P1/P2 human win/loss routes deliver the correct outcome cues and have no silent fields in their final 600-field music windows.
- HYPER MAX: 37 original COM-opponent selections plus focused native pending-stage fixtures cover all 35 retained stages. The focused five-stage route passes in both aspects.
- Shared collection: all 132 retained stages produce 396 fresh left/center/right frames, each pixel-identical to the prior audited output.
- Gem Fighter: all eight stages pass motion, jump, page-change and endpoint checks in both aspects. Original VS commands `0403` and `0404` reach QSound `0C` and `0F`; each actual route has nonzero output in all 459 measured fields after music ingress.
- Alpha 3: both lethal-super replays pass; all 206 captured frames match the prior checked output, with zero native fallback.

The main-player stage inventory contains 203 entries. MAX, Saturn Japanese/English and Publicity USA/Japan retain their byte-identical players and media, covering another 134 entries. Their accepted captures remain labeled as carried evidence. The complete inventory remains 337 entries and 1,011 left/center/right views.

## Reports not independently reproduced

The specific HYPER MAX horizontal line around native row 78 has not been isolated. The upper-corner comparison repairs six captured instances of misplaced fighter pixels; it does not establish that every reported single-line symptom has the same cause.

Eight new Ryu/Gouki/Dark Ryu combinations in both aspects used the original STG02 module. The reported Saturn far-right blank tiles and delayed left hanging string did not reproduce. The existing sixteen-transition Saturn audio replay also did not reproduce the intermittent music dropout. No speculative Saturn patch is included.

## Build and delivery integrity

Windows x64 compilation and maintained content guards pass. Captured gameplay and PCM are from native development execution. Actual target Windows GPU, device playback and frame-time acceptance remain unmeasured; release promotion stays blocked.

Restore the original `Rebuild_Cache`, then every `Current_Rebuild_Overrides` member from the matching current master. The overrides include the complete current `PrivateRestore/CurrentNative/mix` output as well as the existing MAX overrides. A fresh restore must pass `prepare_sfz3mix.verify_aot`; older MIX generated code is rejected. Original private cache bytes and rollback metadata remain separately preserved.

The external delivery manifest binds the signed corresponding source, complete source/cache, Windows patch, full installation and evidence. Do not use filenames, timestamps or this release label as substitutes for those content identities.
