# RC 1.2 Gem Fighter chest and VS music fixes

The widescreen renderer now moves treasure drops with the stage camera. Only tiles from the HUD atlas receive the gauge offset. Previously, an airborne gem that crossed the HUD row could have its lower tiles pushed 64 pixels sideways.

The original one-player and two-player VS tracks now play through the native QSound driver. The recovered Anthology program requests empty bank entries `0403` and `0404` for those two scenes. The Gem Fighter resource handler maps them to `000C` and `000F` as the game submits the requests. The handler uses the existing sound bank and leaves the game's stop commands, volume settings and stage music requests in place.

## Verification

- Chest openings were replayed on all eight stages in 4:3 and 16:9. The split reproduced on five stages before the patch. The affected drops stayed aligned after the patch. The 2,500 matched 4:3 frames were pixel-identical.
- One-player and two-player VS transitions were replayed in both aspect ratios. The patched QSound captures contain the correct cue for each route. The stage theme requests still arrive at the same fields.
- The matching private source archive and full developer build carry the gameplay screenshots, a chest replay and a VS audio comparison. Those captures came from the native gameplay core on the Linux development host. The Windows desktop and GPU check remains open.

The prior battle update is the source baseline at `46b3ff02de139e634c3fa45c5d562a67b3870ad3`. The corresponding-source archive carries the current code and the replay inputs. Use the pinned RC 1.2 owner inputs for a Windows rebuild.
