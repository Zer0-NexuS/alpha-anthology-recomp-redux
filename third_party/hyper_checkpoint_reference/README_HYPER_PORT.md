# Hyper Street Fighter Alpha — 68000 translation checkpoint

Source: USA *Street Fighter Alpha Anthology*, selector record 8. Its `zero9_usa.bin`
is X[544], SHA-256 `4ae0a7353287d5bdc3cbf915b6ef50765a66dcdeb18dce4ef0582dbc58ef9f43`.
The selector directly names X[545–548], X[313], and X[549]. Other resources
can be selected dynamically; the separate extraction package retains the
complete X/Y source pools.

## Completed here

- Adapted the Upper AOT translator to X[544]. It covered all 982,064 words in
  the module's declared text range (`0x1f0080..0x5af140`) as 102,935 blocks.
  There were no unsupported nonbranch opcodes or interpreter fallback.
- Traced a Hyper-specific shared-code closure from its direct targets and
  callback data: 60,861 source instructions, 13,916 blocks, and no unsupported
  emitted instructions.
- Cross-compiled and linked 68 units into native Motorola 68000 bank binaries:
  116,851 total blocks, 22,079,028 bank bytes, all banks <= 1 MiB. The
  dispatch table and service map are generated from the linked symbols.
- Verified that Hyper's copy of the 36-byte shared routine matches the original
  behavior probe for all 256 input byte values. The generated host block at
  `0x1f4710` independently passed the same 256 cases, including its return
  target and nine-instruction count (`test_hyper_probe.cpp`).

The `initial.bin` substitutes X[544] for X[350] in the Upper static image.
The direct host probe and the FBNeo 68000 bank runner both reached a rendered
Hyper title, two-player character and style selections, and a Ryu versus Ken
match. Each ran 5,100 updates with the same scripted controls and no missing
dispatch or trap. Their final 384×224 RGB565 frames matched byte for byte
(SHA-256 `33a149e0454336868fb8ebbbf9eeeb70e821089d939933451d57febab15dc3e0`).
Both probe logs, source, and match screenshot are included in the source
checkpoint. This establishes one visual path, not exhaustive game parity.

The key runtime changes were Anthology selector 8 instead of Upper selector 4,
five mapped Hyper entry points, and video/game RAM mappings such as
`0xa62100→0xbe2100` and `0xa08083→0xb88083`. A normalized 12-word instruction
comparison found 206 matching Upper `0xa6` LUI sites mapping to Hyper `0xbe`.
The Hyper renderer uses that video register bank and the selector's dynamic
graphics bank table.

## Windows FBNeo prototype

Boss selection update 5 adds a single Start tap on Akuma or M. Bison in the
Hyper character grid, followed by any punch or kick. Akuma's original Shin
portrait and Alpha 3 fighter are retained across the style selector. Bison
keeps his name, changes to the blue costume palette, and enables his boss
behavior in ALPHA3. Bison's original portrait and standing sprite use a
selection-only cloth palette adaptation that covers the warm red highlights
at the top and bottom. There is no verified separate Final Bison portrait in
the extracted select screen. No `FINAL` label is added. The saved Hyper NVRAM region
does not contain the Anthology collection's Arcade completion record; this
standalone driver enters Hyper directly. See `BOSS_SELECTION_FIX.md`.

The `hsfan` driver was cross-compiled into a Windows x86-64 FBNeo executable.
Runtime update 2 uses cached x64 blocks of the same translated Hyper code by
default, following the supplied Upper Build 07 CPU stutter fix. It uses the
original shared `ee_state` layout and avoids copying that state into another
emulated dispatcher on each call. `HYPER_CPU=68000`, or the supplied 68000
launcher, retains execution of the linked bank binaries through FBNeo's Sek
core. The six unchanged ROM archives contain 68 native 68000 code banks, five
support/dispatch members, all 871 extracted Anthology X raw/decoded
members, and 559 original Y audio streams. The PE imports SDL2, SDL2_image,
OpenGL, winpthread, and system DLLs; the supplied bundle includes the three
non-system DLLs. Jayde confirmed the startup-fix build runs on Windows. The
runtime update is verified through the complete Linux FBNeo path; Windows
display cadence and input latency have not been measured here.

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

Runtime update 2 retains the verified ROM catalog during play, prepares the
33 MOMO voice/effect banks before play, and inflates music in 16 KiB chunks.
Each music stream owns its ZIP cursor, validates entry size/CRC against the
ROM catalog, and retains consumed ADX bytes for exact loop restarts. Completed
ZIP streams check their decoded payload CRC. There is no new audio archive
format, soundtrack substitution or change to the sample rate.

The Windows x64 executable was cross-compiled and its imports checked.
Runtime measurements and matching captures are in `RUNTIME_OPTIMIZATION.md`
and `analysis/runtime/`. Other Upper-derived debug/menu
addresses, NVRAM, reset and return-to-menu behavior are not fully validated.
The ROM requires the matching custom FBNeo build and is not a stock CPS2 set.

`windows_hyper_port/` carries the driver, renderer and original-source audio
backend. Audio evidence and the table extraction script are in this checkpoint.

## Rebuild

With the matching 08b Upper source tree, Python 3, MinGW-w64 and the m68k
cross compiler installed:

1. Run `python native_upper_rebuild/aot/compile_hyper.py` and
   `python native_upper_rebuild/aot/audit_hyper_dependencies.py`.
2. Run `python native_upper_rebuild/aot/compile_hyper_dependencies.py`.
3. Run `python build_hyper_objects.py`, `python build_hyper_shared.py`, then
   `python link_hyper_banks.py`.
4. Run `python build_hyper_host_archive.py` for the VU/SoftFloat support archive
   and the independent direct host comparison path. The Windows game driver
   uses these host blocks by default and retains the 68000 banks as an option.
5. Run `python extract_hyper_audio.py` against the extracted Y_DATA.BIN and
   manifest, then `python make_hyper_rom.py` and `python stage_hyper_frontend.py`.
6. Build the staged `fbneo/` with MinGW-w64, SDL2 and SDL2_image Windows
   developer files. The bundled FBNeo makefile uses `MAKELEVEL=1` to compile
   objects and `MAKELEVEL=2` to link the Windows executable. The source
   checkpoint is an overlay on the matching 08b Upper source tree.
   The dedicated makefile sets `LSB_FIRST=1`. Delete all old `.o` files in
   `fbneo/obj/` before rebuilding a pre-fix checkout; otherwise stale objects
   retain the wrong byte order. The driver has a compile-time guard for this.

To check the actual frontend integration on Linux, build the host support with
`build_hyper_host_linux.py`, use `objdir=obj-linux/ NAME=fbneo-linux` with the
SDL makefile, and run `python verify_fbneo_startup.py`. It uses the six ROM ZIPs,
SDL dummy devices, and the 5,100-frame fixture, comparing complete audio and
the final frame with the independent 68000 reference captures.

The source scripts assume `anthology/hyper_work/X_0544.dec` in the adjacent
workspace; adjust `SOURCE` in `compile_hyper.py` when relocating the tree.
The imported Upper root binary and C++ runtime are development dependencies,
not evidence that Hyper boots with those services.
