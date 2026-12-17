# MIX service-menu correction — 17 December 2026

The verified user log identifies the previously published Windows EXE `a5e60de329d17addfd6b27742da7ead4029ede114e456b8d0f02896f5f9992fb` and an exit at `0104CC` (`6100`) while selecting System Configuration. The same cold reset,80-field test switch and ordinary menu inputs reproduce that failure.

The adjacent relative service tables at `00F7CA`,`00F7DA` and `00F7EC` have8,9 and11 entries. Inferring their lengths from the distant first handler read subsequent tables as extra offsets. False roots in inline tile data then crossed the real `0104CC` and `010790` instruction boundaries. The generator now fingerprints and respects all three bounds. Nine candidates introduced solely by the old overread are removed; real shared instruction boundaries remain discoverable through their actual control flow.

The expanded menu sweep also reproduced missing `001440` on Memory Check and Configuration Save & Exit. The original reset/exception-vector block,47 entries from `000004` to `0000BF`, now supplies all35 nonzero slots as native roots. Reserved zero pointers remain data. The existing25 object/effect/character tables and signed backward switches remain covered. The complete native registry contains35,744 entries and all9,073 pinned targets. The original five game-media files remain unchanged.

## Current artifacts

| Artifact | SHA-256 |
| --- | --- |
| Windows AlphaAnthology.exe | `545622bdd58d9706f5315d8c76f360db879250fa69ca96802fff89c4a94a12cf` |
| Combined native verification producer | `0dfa820a57b6121120abbcd5159b2d34b90e0476aa22650d57c731613b1c807a` |

The actual Windows PE/COFF table was inspected independently of generated declarations. Every pinned target is present, entry addresses are strictly sorted and every registered function points into executable code. Both builds pass the maintained content and transitive-input guards.

## Verification

- 13 original-input service routes,18,500 fields: all nine main pages, System and Game setting changes, defaults and Save & Exit. System `0104CC` executes100 times; Memory Check and Save & Exit each execute `001440` twice. Both guest CPUs remain native with zero fallback.
- 120,000 cold/title/attract fields: zero interpreted instructions; `045532` executes550 times and `059318`11 times.
- 12,000 sustained gameplay fields in each aspect: projectiles, uppercuts, charge/reverse/double quarter circles and jumps; both earlier gameplay crash handlers execute.
-All28 maintained MIX stages at five poses plus ten cold/attract captures: all150 frames are pixel-identical to the preceding accepted replay.
-Three ordinary-selection VS routes place Chun-Li on P1,P2 and both sides:8,400 fields,320 native calls to `041E86`, no fallback.
-Regression guards reject missing service/trap/gameplay entries, incomplete service/vector descriptors, adjacent-table overreads and the preceding AOT cache.
- 1,189 Windows linked object files are byte-identical to the preceding candidate. Changed objects are MIX generation and the frontend embedding the updated online build identity. The other players retain their existing exact hashes.

Memory Check's built-in PROGRAM ROM NG display is also present when the same supplied MIX data executes55,035,999 original CPU instructions in the independent interpreter reference. Its diagnostic frame is pixel-identical to the native result; the native diagnostic preserves that reference result. This reference-only test is separate from the strictly native release and its zero-fallback acceptance checks.

Captured gameplay and service evidence comes from native development execution, paired with the compiled Windows x64 player. Full Windows GPU/device/frame-time acceptance and release promotion remain held. The separate HYPER MAX single-line/corner/performance and Saturn stage-edge/string reports are not closed by this MIX correction.

Use the matching current source/cache, patch or full-build manifest and exact-hash launcher. The earlier `a5e60de3` executable is the rollback candidate and still has the service bug.
