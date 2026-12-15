# NAOMI Upper — Beta 02 Patch 08 performance repair

The owner reported variable 30–41 FPS in Patch 07. The compiled RAM adapter
removes virtual bus routing for verified plain-RAM accesses while preserving
all device and diagnostic behavior. Encoded framebuffer bytes use bulk copies;
D3D11 staging buffers are reused rather than allocated for each render. The
ordered worker starts its next field before the window thread waits for VSync,
and idle duplicate game presents no longer consume refresh opportunities.

Sharp bilinear is the NAOMI default, with one-time migration of the previous
Normal2x default and persistent explicit filter choices. Four application roles,
native compiled SH4/game ARM, hardware-only D3D11, stereo clocks and exact
59.637405 Hz simulation are preserved. See `evidence/naomi_patch08` for bound
checks and developer-reference captures. Windows GPU speed must be measured on
owner hardware; developer graphics-disabled throughput is not Windows game FPS.

## Preserved implementation record

# NAOMI Upper — active native Windows implementation

The current task requires BIOS-free runtime, statically compiled SH4/game ARM
code, hardware Direct3D11 rendering and four application roles. Dreamcast is
explicitly deferred until the owner supplies its game image. Connect the NAOMI
disc only after the strict production Session reaches battle; then complete
Saturn edge fixes, update the handoff/checkpoint, deliver the beta and pause.

## Current implementation and evidence

- `src/naomi/session.cpp`: loads the validated original cartridge directly,
  native ABI metadata/services, cold game-only AICA sound, JVS inputs and atomic
  128-byte board/game save. BIOS memory accesses are prohibited.
- Ordered game/sound/scheduler on role 1; bounded geometry on role 2; encoded
  resource copies on role 3; window/D3D11 ownership on role 0. Native execution
  remains ordered where the original processors share timing/state.
- `src/naomi/draw_packet.cpp`: triangle/clip/tile preparation only. Raw encoded
  video memory is uploaded. Texture/palette/color/raster/framebuffer export
  executes in the production HLSL kernels, not a CPU pixel decoder.
- `src/naomi/d3d11_video.cpp`: shared Anthology hardware-device guard and GPU
  presentation. Software adapters and the old Vulkan renderer are not player
  fallbacks. Source-bound precompiled cs_5_0 programs are embedded.
- `src/naomi_desktop.cpp`: Anthology logo and HostKit style/font, fixed
  59.637405 Hz cadence, stereo 44.1 kHz audio, Home overlay, F10 FPS, F11 full
  screen, F12 capture, video filters and persistent two-player bindings.
- `tools/build_naomi_player.py`: Windows x64 GUI build with symbol checks
  rejecting SH4/ARM decoders, CPU texture/framebuffer decode, software raster,
  BIOS ARM driver and developer Vulkan code. Only SDL3.dll is a non-system DLL.

The native-service diagnostic completed 20,000,000,010 game cycles, 5,914
renders and 289,305,866 compiled ARM instructions, with zero interpreted CPU
instructions and 3,305,532 nonzero sound samples. Original sound fixtures and
BIOS files are not runtime inputs. See `evidence/naomi_native_services_battle.json`.
This uses original register-derived video timing; production uses the requested
59.637405 Hz fractional SPG cadence without changing CPU/audio clock rates.

Five real command snapshots were replayed through production HLSL against the
independent PVR raster. Battle/map match exactly; select/VS differ by at most
one 8-bit channel step at blended pixels. Native cs_5_0 menu and battle probes
passed. These are developer reference checks, not a Windows GPU/FPS result.

Strict production Session acceptance now passes: 6,000 fields, 5,935 renders,
291,173,844 compiled ARM instructions, zero interpreted SH4/ARM instructions and
zero hardware faults. The run produced 4,436,987 stereo sample frames, with
3,318,525 nonzero left samples and 3,323,395 nonzero right samples. All five
select/story/map/VS/battle snapshots match the private original-callback trace
byte for byte. See `evidence/naomi_production_session.json` and its source inputs.
The Windows player contains no SH4/ARM decoder and no CPU texture/raster path.
Its current SHA256 is 221b40775377af4b41d583567c7f9d3abb8a3a1599f85e6d968121e22725f18f.

The final original-callback trace contributed 42 actual immutable code targets;
main extra seeds are 2,825 and the static discovery emits 9,615 main functions.
The separate helper `tools/build_naomi_session_trace.py` uses a decoder only for
tracing. Its 408,926 decoded instructions are recorded explicitly in
`evidence/naomi_private_production_trace.json`; they are not part of the strict
native proof. Both original allocation callbacks under runtime identity guards
passed in the final native run. The compressed observed logs are retained.

The frontend NAOMI disc is connected through `src/naomi_launcher.h` and the
remembered original-game picker. Existing PS2 selection and Dreamcast placeholder
remain distinct. Contract tests cover 16 cases, the actual menu rendered seven
screens and all 15 mouse hit checks passed. Windows PE/SDL checks cover all four
executables. Actual Windows cross-process lifecycle, GPU output and measured FPS
remain owner acceptance; do not claim those from developer reference captures.

Full NAOMI native 16:9 presentation, complete roster/mode acceptance and rollback
are not complete. The current test entry presents the authentic 4:3 game.
NAOMI settings are `naomi-settings.ini`, board/game save is `naomi-upper.save`,
remembered game path is `naomi-upper-game.txt`, and controls share `controllers.ini`
in the Anthology preferences folder. Game files are validated on launch.

Original input: 180,355,072-byte `sfz3ugd.bin`, SHA256
270668c7d28ab3cc0bbf04aa4b13a58313b8bda9f1bff960f65dd806877bd9a2.
The original 2 MiB BIOS is a private tracing/reference input only. Audited native
service functions are a static adaptation of the service translation, with 52
PC-relative constants folded and data-only ABI tables initialized explicitly.
No BIOS instruction image is installed into game RAM at runtime.

The old checkpoint sections below are historical records, not active orders.
See `docs/ACTIVE_WORK_2026-12-05.md` for current identities and run status.

## Historical pause by owner at source checkpoint 64

Saturn Zero 3 is now the sole active task. Do not resume NAOMI automatically.
The completed native diagnostic reached the Ryu/Birdie VS screen at render 2925,
with no CPU interpretation and locked Free Play. This is not native battle or
Windows acceptance. See evidence/naomi_paused_state.json and
NAOMI_Native_Pause.png. Preserve all compiled source/cache and original traces.

## Current source checkpoint 63: direct JVS, locked Free Play and native intro

A single native MIE/JVS adapter now replaces the absent NAOMI I/O board. Its
6,151 retained original-emulator request/reply pairs match byte for byte.
Maple transport, two-player inputs, policy and cold-save checks pass 9 cases /
78 assertions. Free Play is fixed to actual NAOMI preset 27 (stored as 26),
with both EEPROM records/CRCs repaired on load, read and write. No enable/disable
setting is exposed. Atomic 128-byte saves preserve unrelated settings and reject
truncated files. The diagnostic binds persistent EEPROM through its explicit path.

The original ARM interpreter supplied 2,855 observed game-code locations, each
verified against the retained original image; union coverage is 3,290 locations.
Native main/sound execution reaches the animated intro at 8,000,000,004 cycles,
with 2,327 render submissions, 116,181,540 compiled ARM instructions, 1,894 digital
input reads, zero interpreted instructions and zero missing render contexts.
Both original reset-status words stay zero; both Free Play records stay enabled.
The native executable has neither the SH4 interpreter nor ARM fetch/step symbols.
See evidence/naomi_jvs_free_play.json and NAOMI_Native_Intro.png.

This is bounded native intro evidence, not interactive gameplay, audible-quality,
Windows, performance or final 384x224/16:9 acceptance. The startup diagnostic
retains the game's 640x480 coordinate space. A shared-host software-renderer wait
failed at one second on a repeat; diagnostics now allow a bounded ten-second wait
and report distinct Vulkan errors, without advancing guest timing to hide stalls.
The checkpoint-60 154-byte RAM difference remains open. Next test native Start,
character selection and battle controls. NAOMI stays unlinked; launch connections
remain 1/13 = 7.7% remaining. Windows PA009_Update_04 is unchanged. Restore master
50 + cumulative cache 63 after save confirmation; keep cache 62 until then.

## Current source checkpoint 62: continuous NAOMI rendering and original startup trace

The native renderer now runs continuously through the loading screen and writes
pixels back to the guest framebuffer in the correct NAOMI 32-bit banked VRAM
layout. The same pass handles 16/24/32-bit framebuffer formats; render-to-texture
keeps its separate 64-bit layout. Internal filtering is explicitly nearest.
The device/framebuffer regressions pass 28 cases / 229 assertions, including
literal high-bank addresses and 24-bit pixels crossing bus-word boundaries.

An expanded read-only original-emulator trace observes computed calls and thread
returns. It verified 947 additional original game entry points in one batch.
The compiled game now passes the first post-loading thread entry (0x8c359c64),
reaching cycle 2,190,979,295 with no interpreted SH4/ARM instructions, 492 native
render submissions and no missing render contexts. The original firmware trace also verified helper 0x0c0199f8, now compiled.
The next stop is the reset trampoline at 0x8dfff000. The watch trace identifies
1,878 I/O requests with no attached device and reset word 0x8c4469a8 = 0xFF.
Its bit 4 is explicitly tested by reset predicate 0x8c023ce8. Next implement
one direct native NAOMI I/O adapter; do not bypass the reset predicate.

The original emulator reaches the attract sequence. A separate decoder running
our platform adapters instead returns to BIOS after loading; this is an open
behavior divergence, not an accepted boot transition. Its last three observed
callbacks match BIOS bytes copied into RAM, not the game image, so they were
excluded from game compilation. The checkpoint-60 154-byte RAM difference also
remains open. Continuous texture invalidation is a correctness baseline, not a
performance claim. Final 384x224 presentation and game input remain unverified.

NAOMI stays unlinked. Launch connections: 1/13 = 7.7% remaining, with no defensible
overall-build percentage. Windows PA009_Update_04 is unchanged. Restore master
50 + cumulative cache 62 after save confirmation; preserve cache 61 until then.

## Current source checkpoint 61: first native NAOMI graphics

The native SH4/AICA run now renders the original LOADING GAME NOW screen. The
previous renderer consumed the active build buffer instead of the completed
buffer addressed by the region array. TA context retention/selection now follows
the pinned original backend, including partial restart and parser-only reset.
The renderer also uses the full 16 MiB for background parameter addressing.

At render 50 / cycle 285,878,198 the selected stream contains 344 words (formerly
16 from the wrong buffer). The Vulkan rasterizer draws 20 polygons, including
19 textured sprites, with no unknown parameters or dropped vertices. The captured
640x480 startup image is evidence/NAOMI_Native_Frame50.png; it is a real native
capture, not a menu mockup. It does not establish final 384x224 presentation,
gameplay readiness, audio acceptance or Windows performance. The adapter and
background regression suite passes 14 cases / 101 assertions.

Next: wire continuous native rendering and framebuffer readback, then follow
startup beyond loading against original behavior. The NAOMI disc remains
unlinked. Launch connections are 1/13 = 7.7% remaining; whole-build acceptance
has no defensible numeric percentage. The delivered Windows build remains
PA009_Update_04. Preserve master 50 + cumulative cache 61 once its save succeeds.
The checkpoint-60 154-byte main-RAM comparison difference remains unresolved;
this graphics milestone does not erase that open verification item.

# Separate NAOMI Upper bring-up

The owner-confirmed HYPER entry/music repair is closed. The next connection is
the supplied `sfz3ugd.bin`, a separate SH-4 game. It does not reuse PS2 Upper's
68000 program. Its NAOMI disc remains unlinked until native gameplay works.

The original image is 180,355,072 bytes, SHA-256
`270668c7d28ab3cc0bbf04aa4b13a58313b8bda9f1bff960f65dd806877bd9a2`.
`tools/prepare_naomi_upper.py` checks that identity, both terminated load tables,
all image/RAM bounds, overlaps and aligned entries before extracting the exact
sections. It does not expand or duplicate the entire image.

| Boot mode | Original ROM offset | RAM destination | Bytes |
| --- | --- | --- | --- |
| Game | 0x1000 | 0x8C021000 | 4,194,304 |
| Game auxiliary | 0x968000 | 0x8DD80000 | 8,192 |
| Service test | 0x800000 | 0x8C020000 | 262,144 |

The pinned SH-4 toolchain reference is phobos665/dream-recomp commit
`51ca2766d2ebeae9caacda4e305eacb88cf64013` (GPL-2.0). Original and locally
adapted file hashes are retained in `evidence/naomi_recomp_reference.json`.
The selected memory profile has 32 MiB main RAM, 16 MiB VRAM and 8 MiB sound
RAM; the original Dreamcast profile remains the default. Its original memory
tests and the NAOMI capacity/alias/bank tests pass: 12 cases, 8,388,736 assertions.
The auxiliary section no longer aliases lower main RAM.

## Reproduce the bounded checks

```sh
python3 tools/build_naomi_check.py --mode memory
python3 tools/build_naomi_check.py --mode boot --snapshot-prefix /tmp/upper-native
python3 tools/build_naomi_check.py --mode reference --snapshot-prefix /tmp/upper-reference
```

The builder keeps fingerprinted objects and generated AOT. Host tool compilation
uses two bounded workers; no independent game task runs concurrently. The native
boot target contains no SH-4 interpreter. `reference` is an explicitly separate
development decoder, never a shipping executable. Literal folding is disabled
for this first program so mutable pools are read from guest memory.

The initial conservative pass emits 884 functions and 50,395 instructions.
That covers 98,552 code bytes of the 4 MiB loaded section, which also contains
data; it is not a complete-function percentage. Two discovered illegal/data
words still produce strict failure stubs. No missing target is silently executed.

## Firmware integration (checkpoint 55 work)

The owner supplied `naomi_boot.bin`: 2,097,152 bytes, SHA-256
`d821817411834ea0e98ae48b1e2268b12e7d599630556fa5da1792c6e1a2c66f`.
CRC32 `d2a1c6bf` and SHA-1 `6d27d71aec4dfba98f66316ae74a1426d567698a`
match Flycast's catalog entry `epr-21576g.ic27`, NAOMI Japan revision G.
The original attachment is unchanged. `tools/prepare_naomi_firmware.py`
validates its identity and preserves one private cached copy outside the
third-party source repository. It rejects other input identities.

The original initializer at 0x8C107A78 now copies the original 0x7000-byte
service image from BIOS ROM 0xA0060000 to RAM 0xAC018000 itself. No copied
service bytes are preloaded into guest RAM. The two actually observed table
entries, 0x0A at 0x0C0183A4 and 0x0B at 0x0C0183BC, are statically compiled
from that exact image as a second native module. RAM-alias dispatch uses the
existing physical-address registration. No guessed success hook or runtime
SH-4 interpreter is present in the native diagnostic.

The first-service boundary and the subsequent hardware boundary pass separate
native/decoder comparisons: all 32 MiB RAM, 16 MiB VRAM, 8 MiB sound RAM and
architectural registers agree. PC sampling and cycle/deadline estimates are
explicitly excluded. The native path reports zero interpreted instructions.
The native boot now reaches the original serial port initialization write at
0xFFE80020 (SCSPTR2, SH7750 manual section 16.2.11), value 0, size 2. That is
SCIF, not the UBC block at 0xFF200000. The diagnostic deliberately stops on
unmapped hardware; it does not silently substitute a register-success stub.

Evidence: `naomi_firmware_input.json`, `naomi_firmware_slot0a_differential.json`,
`naomi_firmware_differential.json`, `naomi_firmware_native.log` and
`naomi_firmware_reference.log` under `evidence/`.

## Original BIOS boot-data observation

The pinned original-emulator reference is Flycast v2.7. The official AppImage
SHA-256 matches GitHub's asset digest; `prepare_naomi_oracle.py` checks it.
`naomi_oracle.py` uses a private configuration and the owner's unchanged BIOS
and game. `UseReios=false` is recorded by the emulator. The Lua observer uses
memory reads only: no code/RAM writes, injected inputs or ROM patches.

The first service image appears at VBlank 25. At VBlank 600 the game entry is
not loaded; at VBlank 661 the original first 128 entry bytes are visible and
match the supplied section. All 28,672 service-code bytes match the original
BIOS image exactly. The 68-byte and 20-byte service-data payloads agree between
the pre-load and loaded-entry observations. This is VBlank sampling, not an
instruction breakpoint at entry. Logs, checksums, a private EEPROM/NVRAM profile
and an original-emulator attract capture are retained in `cache/oracle/naomi/`
and `evidence/naomi_original_bios_reference.json`.

`prepare_naomi_boot_environment.py` verifies those inputs before restoring only
the two measured BIOS data payloads for the development diagnostic. It does
not preload firmware code, restore an entire BIOS state or implement shipping
settings persistence. Native service outputs match the original payloads at
the destinations specified by original caller literals 0x8C109310/314. The
native/decoder comparison again matches registers and all 56 MiB memory.
See `naomi_boot_environment_differential.json`. A later release needs its own
persistent board settings model instead of depending on this analysis fixture.

## Serial pin initialization

`src/naomi/scif_port.h` implements the SCSPTR2 direction/data register from
SH7750 manual section 16.2.11. Reserved bits are masked, RTS/CTS direction is
honored, and SPB2DT always reads RxD even while the separate TxD is driven.
Invalid widths/addresses fail. Three cases and 15 assertions pass. UART FIFOs,
baud generation and serial interrupts remain unmapped, rather than reporting
success from an incomplete serial device.

Native/reference execution now passes the original serial pin initialization
and agrees at the next strict hardware access, normal-interrupt PVR-DMA trigger
control 0xA05F6940, a 32-bit write of zero from the original initialization
table at 0x8C3C302C. See `naomi_scif_boot_differential.json` and the paired logs.
This is the next sole hardware task. No native gameplay, Windows execution,
frame rate, NAOMI sound, JVS input or 16:9 acceptance is claimed. The NAOMI disc
stays unlinked. DreamShell remains an inspected layout reference only, with
none of its firmware binaries or code linked or copied into this project.

## DMA connection checkpoint 56

The original four DMA-trigger disables are supported. Arming an unconnected
interrupt-trigger engine fails explicitly. Normal/external mask widths come
from the pinned Flycast bus implementation. Two cases and 15 assertions pass.

The existing G2 copy/completion core is connected to the NAOMI memory profile.
The original Dreamcast regressions and NAOMI high-RAM/high-sound-RAM transfers
pass, including the 1,024-cycle completion boundary and reverse copies. A
reference-register audit found that TSEL=5 was truncated to 1 and the length
mask retained reserved bits. The new regression fails all eight relevant checks
before the two mask corrections and passes afterward. Four G2 cases, 290
assertions now pass; hardware-trigger engine support is still guarded.

The PVR-DMA data path is implemented from the pinned reference. Register
masks, forward/reverse copies, high NAOMI RAM/VRAM banks, channel-zero completion
and its Holly interrupt pass two cases and 211 assertions. Its completion model
is the reference's immediate copy, not cycle-accurate hardware timing. Unsupported
address windows fail before copying; interrupt-triggered starts remain guarded.

At the next strict stop, 0xA05F7418 (G1 DMA start, value zero), native/decoder
architectural registers, all 56 MiB memory and 360 bytes of DMA configuration
state agree. The original trigger values [5, 5, 5, 0] and all four disable writes
are independently checked. This does not establish full gameplay or hardware
parity. G1 cartridge/storage DMA is the sole next task.

The build cache now fingerprints compiler-generated transitive dependencies
and object bytes. Five regression checks cover actual execution, unused-header
reuse, used-header invalidation, flag separation and corrupt-object recovery.
The measured subsequent host build plus bounded boot takes 3.30 seconds; that
is not a gameplay frame-rate or Windows performance measurement.

## G1 storage and observed callback closure (checkpoint 57)

`g1_dma.h` connects the supplied immutable cartridge image to the NAOMI G1
controller. It follows the pinned original-emulator ROM-board path: 1,024-byte
scheduled blocks, 10 SH-4 cycles per byte, 32-byte tail rounding, progress
counters, completion IRQ, disabled/busy-start handling and cancellation.
Out-of-image or out-of-main-RAM requests fail before copying. The cartridge
PIO ports support original halfword reads, auto increment, shared DMA offset
and immutable ROM writes. An absent DIMM is identified as in that ROM-board
profile; serial board ID and multiboard devices remain unmapped. G1 passes two
cases/4,188 assertions; cartridge ports pass two cases/51 assertions.

Native startup passes the original G1 initialization and reaches the observed
callback 0x8C3492FC. At that matched boundary, registers, all memory and DMA/G1
state agree with the decoder. A read-only callback monitor then captures 32
actual indirect targets in one bounded reference run. Two new static entrypoint
seeds match 128 original bytes each; 30 are already registered entries. A seed
can split an already compiled containing function. No pointer sweep is used.
The native graph now has 894 functions, 50,438 instructions and 98,706 code bytes;
two existing illegal/data-word strict stubs remain. This is not whole-game
coverage. Both firmware service functions remain separately compiled.

After that one batch compile, native/reference execution agrees through the
first unmapped AICA control read, 0xA0702C00. This includes architectural
registers, all 56 MiB memory, 360 bytes of DMA state and 92 bytes of G1/cartridge
state. The monitored versus unmonitored reference is byte-identical even in
PC and clock/deadline fields. The native binary links no SH-4 decoder.

No game-initiated G1 transfer or PIO read has occurred at this early sound-init
boundary; the data paths are validated by synthetic transfer tests. This is
not a native title-screen or playable-game milestone. The sole next task is
original-emulator observation of AICA startup state, then native sound-interface
wiring. Persistent release settings, complete AICA execution, graphics, JVS,
frame rate, Windows and 16:9 acceptance remain open; the NAOMI disc stays unlinked.

## AICA observation, capacity fix and native ARM compiler (checkpoint 58)

Read-only original Flycast observation with UseReios=false records ARMRST=0
and a running BIOS driver before game entry. The game is observed asserting
reset at VBlank 698 and releasing its new sound driver at 704. The stored
first-256-KiB ARAM snapshots include mutable data; their full hashes are snapshot
identities, not immutable code signatures. The observation is not an exact
instruction breakpoint or a complete restorable AICA state. See
`evidence/naomi_aica_original_reference.json` and `cache/oracle/naomi/aica/`.

The reference ARM and mixer previously retained a 2 MiB mask after the NAOMI
memory profile was added. A new red regression demonstrates that high-bank
ARM accesses and PCM output alias low memory. ARM instruction/data access,
PCM8/16, ADPCM and DSP ring-buffer accesses now receive the external memory
profile size explicitly, avoiding constructor access to uninitialized AICA
members. Unsupported RAM geometries fail. The existing Dreamcast cases and
new NAOMI tests pass: 19 cases and 7,184 assertions. See naomi_aica_memory.json.

`emit_naomi_arm.py` expands the pinned GPL ARM semantic table once at build
time and selects only the operation/condition for each verified opcode.
Generated C++ contains no runtime opcode decoder. Initial whole-table C++
template instantiation exhausted compiler memory; build-time case selection
replaces that approach. `build_naomi_arm.py` validates observed code bytes,
keeps incremental objects and builds separate development and native-only
checks. Missing code or any opcode mutation fails, without decoder fallback.

The isolated game-driver check starts both cores from reset using the same
original observed ARAM snapshot. Across 16,384 sample ticks it passes 768
observed code locations, 1,080,823 instructions and 347 FIQs. Architectural
registers, cycle balance, all 8 MiB ARAM, AICA registers and stereo samples
agree at the diagnostic checkpoints. Native-only execution has no fetch/decoder
symbols and zero interpreted instructions. This path waits silently for SH4
commands: it does not verify audible game music or a complete driver library.
See `evidence/naomi_arm_game_aot.json` and `cache/aot/naomi_arm_game/`.

```sh
python3 tools/build_naomi_check.py --work /tmp/alpha-naomi-build --mode aica
python3 tools/build_naomi_arm.py --image cache/oracle/naomi/aica/reset_0_frame_704.arm.bin --work /tmp/alpha-naomi-arm-game --phase trace --samples 16384
python3 tools/build_naomi_arm.py --image cache/oracle/naomi/aica/reset_0_frame_704.arm.bin --work /tmp/alpha-naomi-arm-game --phase differential --samples 16384
python3 tools/build_naomi_arm.py --image cache/oracle/naomi/aica/reset_0_frame_704.arm.bin --work /tmp/alpha-naomi-arm-game --phase native --samples 16384
```

Next is an instruction-exact original AICA/ARM handoff trace at SH4 entry,
then native game sound-interface integration. BIOS-driver state is not yet
restored and AICA is not yet mapped in the strict native game diagnostic.
That diagnostic still stops at A0702C00. No NAOMI gameplay, Windows execution,
performance or widescreen acceptance is claimed; its card stays unlinked.

## Exact AICA handoff and coupled startup (checkpoint 59)

A private hash-pinned Flycast v2.7 build observes SH4 entry 0x8C021000 before
the first game instruction is fetched. The original BIOS and game run unchanged;
UseReios is disabled and the original SH4/ARM interpreter backends are selected.
The observer writes the original V59 sound serializer and independent raw
sidecars. A separate optional experiment freezes SH4 at entry and advances only
the original AICA for 16,384 samples. The comparison is explicitly an isolated
experiment, not the original game's complete audio trace.

The saved archive includes raw captures, independently checked sidecars, exact
metadata and original entry RAM/context for analysis. Its small compressed form
avoids retaining a second expanded capture in the master. The capture includes
host-specific SH4 context bytes; these are not blindly restored as native state.
The rebuild tool pins source, dependencies and all observer hooks. Only that
private reference build uses the emulator; no emulator is shipped as NAOMI.

Pointer-free AICA state restoration preserves ARM banks/flags/interrupt latches,
cycle balance, three timer phases, 64 sample/envelope/filter/LFO channels and
DSP execution state. Derived host pointers are rebuilt without key-on/reset
side effects. Wave RAM and outer scheduler deadlines are separate. An active
stereo test resumes the same CPU and audio trajectory, and invalid states are
rejected atomically: 21 cases, 8,224 assertions. This is not yet the final
save/rollback API or full-machine BIOS-state restoration.

The independent original comparison matches CPU, timers, all registers and
channels, DSP, 8 MiB sound RAM and every stereo sample. BIOS ARM AOT executes
1,139,447 instructions, 373 FIQs and 268 observed locations without a runtime
decoder. This BIOS idle path is silent. Original game-driver regression remains
separate; neither isolated result proves the complete music library.

The strict SH4 game diagnostic now maps AICA, restores the verified sound
entry and runs the compiled BIOS ARM driver alongside compiled game code. It
passes the former A0702C00 boundary and stops at the next unimplemented device,
RTC read A0710000. The native stop is at 51,843,388 SH4 cycles. It produces
11,431 sound samples, 794,959 ARM instructions and 260 FIQs. The paired development
decoder agrees on architectural registers, all 56 MiB RAM/VRAM/ARAM, DMA/G1 and
canonical AICA execution state. Native main and sound decoder symbols are
absent. Timing estimates differ by one SH4 cycle; original scheduler phase
is not claimed. The disc stays unlinked.

```sh
python3 tools/prepare_naomi_sound_handoff.py --output /tmp/alpha-naomi-handoff
python3 tools/build_naomi_arm.py --image /tmp/alpha-naomi-handoff/bios-driver.bin --work /tmp/alpha-naomi-arm-bios --samples 16384 --phase trace --entry-state /tmp/alpha-naomi-handoff/entry.aica --expected-state /tmp/alpha-naomi-handoff/isolated.aica
# Repeat with --phase differential, then --phase native.
ALPHA_NAOMI_CYCLE_LIMIT=100000000 python3 tools/build_naomi_check.py --mode boot --work /tmp/alpha-naomi-build --sound-entry /tmp/alpha-naomi-handoff/entry.aica --snapshot-prefix /tmp/upper-native
ALPHA_NAOMI_CYCLE_LIMIT=100000000 python3 tools/build_naomi_check.py --mode reference --work /tmp/alpha-naomi-build --sound-entry /tmp/alpha-naomi-handoff/entry.aica --snapshot-prefix /tmp/upper-reference
```

Evidence: naomi_aica_handoff.json, naomi_aica_boot_differential.json,
naomi_arm_bios_{trace,differential,native}.log and naomi_aica_{boot,reference}.log.
The next sole device task is RTC semantics, then further strict startup work.

## Current source checkpoint 60: RTC, single-pass sound adapter and interrupt resume repair

NAOMI Upper remains the sole active connection. Its RTC adapter passes 3 cases /
31 assertions; the previous pre-interrupt boundary matches all 56 MiB and full
AICA state. The live sound adapter selects original BIOS/game AOT once per ARM
reset release, without chained adapters or CPU decoding. The game sound trace
validates 1,094 instruction locations against the original image. Copied IRQ
vectors and the auxiliary section now execute compiled original code. Defined
BIOS service-table exports are compiled together, without speculative scans.

A traced task switch exposed a translator bug: the resume-entry IRQ poll saved
function entry instead of the actual continuation. This repeated the prologue
and corrupted a pointer. The emitter now records resume_pc. The generated-code
regression passes 8 behavioral checks and demonstrably fails with the former
behavior. Native startup reaches 300,001,159 cycles and the longer 1-billion-cycle
budget with zero interpreted SH4/ARM instructions. The 300M run completes 54
render submissions, has 4,172,323 native ARM instructions and 66,152 silent samples.
These are diagnostic counters, not measured game frame rate or visual acceptance.

At the paired 300M stop, CPU architectural registers, all VRAM/ARAM, AICA execution,
DMA and cartridge state match the separate decoder. Main RAM differs by 154 bytes;
full snapshot parity has NOT passed and those differences remain unclassified.
The native/reference cycle estimates differ by 9. The repeated graphics-wait PC
is a sampling point, not proof of a permanent stall: completed renders advance.
Next: capture and inspect native rendered frames, then compare original behavior
and continue the remaining native device/input work. NAOMI stays unlinked.

Restore master 50 plus cumulative cache 60 once saved; retain cache 59 until
that save succeeds. Windows delivery remains Update 4. No playable, audible,
performance, Windows or widescreen acceptance is claimed. Launch connections:
1 of 13 remaining (7.7%); whole-project completion remains unmeasured.

Reproduction additions:

```sh
python3 tools/check_naomi_resume_irq.py --work /tmp/alpha-naomi-build
ALPHA_NAOMI_CYCLE_LIMIT=300000000 python3 tools/build_naomi_check.py --mode boot --work /tmp/alpha-naomi-build --sound-entry /tmp/alpha-naomi-oracle/exact-audio-interpreter/entry.aica
```

Evidence: `naomi_resume_irq_regression.json`, `naomi_live_boot_comparison.json`,
`naomi_live_sound_trace.json`, `naomi_rtc_boot_differential.json`,
`naomi_live_native.log`, `naomi_live_reference.log`, `naomi_extended_native.log`.
The strict comparator supports paired cycle-budget stops and intentionally
rejects the 300M main-RAM differences; no exclusions were added to conceal them.
