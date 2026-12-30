# Street Fighter Alpha Anthology v1.3

This Windows x64 source snapshot brings the collection and its companion players together. It includes the cumulative changes since the [December 17 baseline](https://github.com/Zer0-NexuS/alpha-anthology-recomp-redux/commit/103f7647b12430ec55a6bf5c15c52d38d1dba5d9). The [player contract](../reference/v1_3_release_contract.json) identifies the reference build. Windows release approval remains open.

## Changes for players

- **Startup** saves fullscreen and opening movie preferences. Alt+Enter toggles the current window. During the movie, plain Enter skips it.
- **Video** saves Fill and five independent filter choices by game. The filters are Normal 2x, CRT, Bilinear, Bilinear Sharp and Nearest. Widescreen and Fill disable bezel art. Returning to 4:3 restores the saved bezel choice.
- **Alpha and Alpha 2** have updated widescreen HUD composition, portraits and stage coverage. The Alpha 2 family retains its own meter dimensions.
- **Alpha 3, MAX, HYPER and HYPER MAX** include stage and HUD corrections, scrolling KO bars, transition work and updated fighter framing. HYPER audio prepares the requested stream before playback.
- **Super finishes** use centered, proportional background zoom on supported widescreen paths, including Gem Fighter.
- **Dreamcast and NAOMI** have updated display controls and bezel handling. Dreamcast includes the startup logo drawing order correction and English dialogue spacing for Akuma in Original mode.

## Development setup

Start with [the build guide](BUILD.md) and [media requirements](RC1_2_MEDIA_REFERENCE.txt). Prepare licensed inputs, locally generated game code, compiler, SDK and caches separately. The three handheld and console emulator profiles use an external player. The source checkout contains no new game media or release executables.

For an installed collection, the opening movie belongs at `data/menu/SFAA-Intro.mp4` relative to the launcher. Enable **Startup → Video Intro** and restart. For development, use the approved 1080p H.264/AAC file in `assets/source/SFAA-Intro.mp4`. Run `python3 -B tools/prepare_startup_intro.py` to verify the file and stage it in the menu cache. The script rejects the older master before changing the destination. Windows N editions require Media Feature Pack support.

Regenerate the Dreamcast translation with the updated English adapter. Prepare the Upper sound units with `tools/prepare_upper_finisher_sound.py` and supply the resulting directory as the additional sound input. Keep generated units outside Git. The online ID in the contract records the reference build. The source tree consolidates files originally built in separate player directories. Recompute the fingerprint with the actual generated inputs for any new build, and only connect peers using matching builds.

## Verification

Verify provenance in a clean checkout before adding local inputs. The [repository README](../README.md#source-provenance) has the command. Run the source checks with Python 3.11 or later. The Linux display tests use a C++20 compiler, an SDL3 SDK with include and lib directories, FFmpeg, a prepared menu directory and a new output directory. They write captures and temporary test preferences to that output directory.

```sh
python3 -B tests/test_release_visual_gate.py
bash tests/check_v13_display.sh "$SDL3_PREFIX" "$MENU_DIRECTORY" "$OUTPUT_DIRECTORY"
```

| Check | Result |
| --- | --- |
| Windows cross-compilation | All six player entry points, the intro player and the Dreamcast language adapter compiled. |
| Recovery | Relinking the archived objects reproduced all six reference executable hashes. This check used the original per-player build inputs. |
| Startup and video | 49 sequence checks, 4 startup combinations, 60 menu hit tests and 8 fullscreen switches passed. The movie decoded completely and SDL presented 888 frames. |
| Per-game settings | 1,152 combinations across 18 settings keys, 1,728 disabled bezel checks and 195 portable keyboard and fullscreen configurations passed. All 32 filter masks were checked in both orders. |
| Rendering and audio | 12 shader bindings verified across Saturn, MAX and CP Changer. HYPER music checks covered 2,240 lookups and 124 unchanged original indices. |
| Localization | 36 story slots and 37 victory slots passed the English resource tests, including split reads, relocation, buffer reuse and language isolation. |

## Open checks

All six reference executables contain the v1.3 window title. The MAX, Saturn and CP Changer reference binaries also contain a legacy RC 1.2.3 string. The consolidated tree uses the shared v1.3 header. Rebuild those players, verify their captions and menus, and refresh their hashes before release. The strict label check intentionally rejects mixed labels.

The host display test uses FFmpeg and the SDL software renderer. Actual Windows 10/11 GPU output, Media Foundation playback and audio sync, fullscreen switching, external player window recreation, dialogue placement, battle stability and the [stage regression checks](BUILD_VERIFICATION.md) still require target hardware. No executable release is promoted by this source update.
