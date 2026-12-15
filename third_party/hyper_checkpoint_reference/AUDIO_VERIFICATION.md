## Audio restored

Hyper's actual command table is at runtime `0x5cb300` (X[544] offset
`0x3db300`), with 4,608 entries. The instruction sequence at
`0x5aa178..0x5aa184` computes that address. The earlier candidate at
`0x5cbd00` began 320 commands too late and must not be used for routing.
The mailbox is `0xbe0001..0xbe001f`.

No dedicated Hyper Z80/QSound program was found. The six Z80 program members
belong to the other Anthology titles: X[221], X[250], X[287], X[388], X[532],
and X[540]. Hyper's selector and dispatcher use Anthology's ADX recordings,
X[313] announcers, and MOMO/Sony ADPCM effect/voice banks X[314..346].
The matching source assets are played directly at 48 kHz stereo, preserving
ADX loop points and the effect envelopes. This is the original Anthology audio
backend, not a recovered Hyper QSound ROM or a hardware CPS2 audio conversion.

The ROM set contains 944 program/graphics members in `hsfan.zip` and all 559
referenced Y streams in `hsfana01.zip` through `hsfana05.zip`: 1,503 members
total. FBNeo's `NativeGetZipName` callback lists all six archives, so standard
CRC-checked ROM loading resolves the audio automatically. All six ZIPs go in
the same `roms` folder, without extraction or joining. This download retains
alternate soundtrack data rather than substituting another game's tracks.
The game emits unused title requests 0x00a0/0x00a1 whose table rows are zero;
they remain silent as specified by that table.

Validation:

- All 4,608 sound-table entries resolve: 564 music commands, 55 announcer
  commands and 3,444 effect/voice commands. The remaining 545 entries are empty.
  Every command was dispatched and its first audio frame decoded without an
  asset, cue-range or decoder error.
- Tracks Y[1], Y[2], and Y[56] decode identically to FFmpeg over their declared
  sample counts; FFmpeg's terminal ADPCM block padding is excluded.
- Loop histories, stop-to-silence and finite stereo effects pass.
- Both direct and 68000 paths ran 5,100 gameplay frames. All 16,422,000 bytes
  of captured stereo audio match exactly (SHA-256
  `967ce9c8a0bb8458642bc8f31153be99d87ccdbe73b5b459d651b2acfba1e970`).
  The final gameplay frame also matches the prior visual proof.
- A 6,800-frame direct run exercised specials and round transitions: 107
  commands, including 87 effect/voice calls and 8 announcer calls, with no
  unmapped commands. The supplied preview is from this direct reference run.
- Startup fix 1: the complete Linux FBNeo SDL frontend, actual six-ZIP ROM
  loader and Sek 68000 integration ran 5,100 frames with dummy video/audio
  devices. Both its full audio capture and final frame match the reference
  hashes above exactly. The test reported 37 sound commands, zero unmapped
  commands, both players fighting, and 805 stereo samples per frame at 48 kHz.
  This test reproduced the previous immediate exit, confirmed the `LSB_FIRST`
  build correction, and checked the actual integration rather than only the
  standalone CPU runner. See `STARTUP_FIX.md` and the startup verification JSON.

Runtime update 2 adds resident, decoded MOMO voices/effects and incremental
ZIP-backed ADX reading. It retains the audio sample rate, envelopes and loop
predictors; new matched full-runtime captures are recorded in
`RUNTIME_OPTIMIZATION.md`. The preceding startup-fix build was confirmed
working on Windows by Jayde. This update's Windows display cadence and
controller latency have not been measured. Other Upper-derived debug/menu
addresses, NVRAM, reset and return-to-menu behavior are not fully validated.
The ROM requires the matching custom FBNeo build and is not a stock CPS2 set.

`windows_hyper_port/` carries the driver, renderer and original-source audio
backend. Audio evidence and the table extraction script are in this checkpoint.
