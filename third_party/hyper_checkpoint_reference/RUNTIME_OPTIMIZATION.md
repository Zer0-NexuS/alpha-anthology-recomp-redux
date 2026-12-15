# Hyper Street Fighter Alpha — runtime update 2

This update applies the CPU approach described in
`SFA3_Upper_Windows_CPU_Stutter_Fix_Log.md` to Hyper, and removes the large
music-loading stalls found while profiling the full FBNeo frontend.

## Install

Close the emulator. Extract `Hyper_Alpha_Runtime_Update_02.zip` into the existing
emulator folder, replacing matching files. Keep the six existing ROM ZIPs in
`roms`. Run `Start_Hyper_Alpha.bat`, or the gamepad launcher as before.

The normal launchers now use cached x64 blocks. `Hyper_Alpha.log` should report
`Hyper CPU: cached host blocks`. `Start_Hyper_Alpha_68000.bat` selects the retained
68000 backend for comparison. That backend still incurs the extra CPU cost.

## Changes

- **Cached host execution:** the same 116,851 generated Hyper/shared blocks are
  linked directly into the executable and indexed by guest program counter.
  They operate on the original `ee_state`/`ProgramState` layout. This avoids
  running the translated logic through another emulated 68000 dispatcher and
  repeatedly transferring its compact state. The 68000 banks and backend remain
  available; this is an emulator acceleration, not a new stock CPS2 ROM.
- **Resident voices and effects:** all 33 MOMO banks are prepared before play,
  replacing the six-bank eviction cache. Initial resident audio data is
  40,657,676 bytes (38.78 MiB), including announcer data. This trades memory and
  startup work for fewer loads and decodes during a fight.
- **Persistent ROM catalog:** Hyper retains the archive lookup built at startup,
  so each subsequent asset load does not reopen and scan all six archives.
- **Incremental music reads:** a private ZIP cursor supplies original ADX data in
  16 KiB chunks instead of inflating a whole track when it starts. Consumed bytes
  remain cached for backwards loop reads. Entry size and CRC metadata are checked
  before playback; the full payload CRC is checked when the entry has been read
  completely. Music that stops early has not undergone that final payload check.

Original Anthology ADX/Sony ADPCM audio is retained, including its sample rates,
loop points and mixing behavior. No dedicated Hyper QSound program was found in
the existing extraction. The 59.63 Hz game clock, 48 kHz output, frontend pacing
and V-Sync settings are unchanged.

## Measured result

Both builds ran the same scripted 5,100-frame Ryu–Ken route through the full
Linux x86_64 SDL frontend, using the packaged ROMs and ZIP loader. These values
measure game, audio and drawing work inside a frame; they exclude the intentional
frame-pacing wait and diagnostic capture writes.

| Frame processing | Previous startup-fix build | Runtime update 2, host CPU |
| --- | ---: | ---: |
| Mean | 11.218 ms | 0.880 ms |
| 95th percentile | 26.452 ms | 1.546 ms |
| 99th percentile | 31.481 ms | 2.906 ms |
| Maximum | 112.886 ms | 22.713 ms |
| Frames exceeding 16.77008 ms | 978 / 5,100 | 1 / 5,100 |
| Maximum audio-command update | 56.837 ms | 1.382 ms |

Mean frame processing fell by 92.15%. The remaining 22.713 ms outlier contained
18.410 ms in game execution and 4.287 ms in drawing, with no asset load recorded.
The measurements do not establish its cause or prove that every hitch is gone.
Runs were taken in a shared Linux environment, with build activity overlapping
some profiling; timings are observational rather than an isolated hardware
benchmark. Windows display cadence and controller latency have not been measured
for this update. The preceding startup fix was confirmed working on Windows by
Jayde.

## Behavior checks

The original build, optimized host backend and retained 68000 backend produced
identical SHA-256 hashes for all 21 captures: 17 sampled images, the final image,
complete audio, full 32 MiB guest RAM and the canonical CPU/register/scratch/VU
state. Each completed 5,100 frames with 345,227,085 guest instructions including
initialization, 37 sound commands and zero unmapped sound commands. The profiled
frames alone contain 342,357,150 guest instructions.

The full audio capture contains 16,422,000 bytes. Its SHA-256 is
`967ce9c8a0bb8458642bc8f31153be99d87ccdbe73b5b459d651b2acfba1e970`.
The final image SHA-256 is
`33a149e0454336868fb8ebbbf9eeeb70e821089d939933451d57febab15dc3e0`.

This confirms the tested route retained gameplay state and audio exactly. It is
not coverage of every character, mode, reset path or music loop. Earlier decoder
and asset validation remains recorded in `AUDIO_VERIFICATION.md`.

The Windows package includes machine-readable comparison data and both final
run logs under `verification/`. The updated source checkpoint contains the
profiling script, raw frame CSVs, summaries and logs under `analysis/runtime/`.
`HYPER_FRAME_PROFILE=1` enables `hyper_frames.csv` for a local timing capture.
`HYPER_VERIFY=1` enables the scripted verification route; leave it unset for play.
