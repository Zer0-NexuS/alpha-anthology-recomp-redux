# Build Street Fighter Alpha Anthology v1.3 for Windows x64

Use [build_v13.py](../tools/build_v13.py) from the repository root. Choose the target that matches the inputs you have.

| Target | What it builds | What you supply |
| --- | --- | --- |
| `launcher` | `build/v13/launcher/AlphaAnthologyDisc.exe`, the disc import and selection UI | LLVM-MinGW and the Windows x64 libsodium SDK |
| `collection` | `build/v13/collection/AlphaAnthology.exe`, the main player including HYPER MAX and MIX | The same tools, SDL3 and the prepared collection inputs below |

**Start with the launcher on a fresh clone.** It builds without game data. The main player needs generated native code and verified menu inputs that are excluded from Git. A disc image alone cannot satisfy those checks. The helper does not download games, copy files into an installation or package the companion players.

## 1. Prepare the build host

The tested route cross-compiles on x86-64 Linux. On Windows, use a Linux shell in WSL2 and keep the checkout in its Linux filesystem. Choose a path without spaces or personal identifiers. Some diagnostics embed the checkout path in the executable. Use Python 3.11 or newer with assertions enabled. The example keeps the virtual environment outside the source tree.

```sh
git clone https://github.com/Zer0-NexuS/alpha-anthology-recomp-redux.git
cd alpha-anthology-recomp-redux
python3 -m venv "$HOME/.venvs/alpha13"
. "$HOME/.venvs/alpha13/bin/activate"
python3 -m pip install cryptography
```

Run the [source verification command](../README.md#source-provenance) **before** adding SDKs or other local files. The signature covers the entire clean checkout, including files that Git would ignore.

Download the Linux x86-64 UCRT toolchain from [LLVM-MinGW releases](https://github.com/mstorsjo/llvm-mingw/releases). The reference uses `20261202`. The [build inputs](../BUILD_INPUTS_RC1_2.json) record its archive hash. Extract it and set `TC` to the directory containing `bin`. Adjust the path below to your installation.

```sh
export TC="$HOME/opt/llvm-mingw-20261202-ucrt-ubuntu-22.04-x86_64"
"$TC/bin/x86_64-w64-mingw32-clang++" -dumpmachine
```

The target should be Windows x86-64. Keep the toolchain's driver symlinks intact. If both MinGW clang drivers are on `PATH`, you can omit `--toolchain "$TC"`.

## 2. Add the Windows libraries

Use the x86-64 MinGW packages from [libsodium](https://download.libsodium.org/libsodium/releases/) and, for the main player, [SDL](https://github.com/libsdl-org/SDL/releases). The reference SDK uses libsodium 1.0.22 and SDL 3.4.20. Copy the matching include and library trees into `third_party/RecompHostKit/vendor/windows/`. Keep the following relative paths.

| Relative path | Purpose |
| --- | --- |
| `include/sodium.h`, `include/sodium/`, `lib/libsodium.a` | Static libsodium for both targets |
| `include/SDL3/`, `lib/libSDL3.dll.a` | SDL headers and import library for the main player |
| `bin/SDL3.dll` | Matching runtime for the main player on Windows |

## 3. Compile the launcher

```sh
python3 -B tools/build_v13.py launcher --toolchain "$TC" --check
python3 -B tools/build_v13.py launcher --toolchain "$TC" --jobs 4
```

A successful build prints the executable path and its SHA-256. Keep `AlphaAnthologyDisc.build.json` in the build directory for local verification. The launcher can import supported files. Launching a game also requires its player and matching runtime data.

## 4. Compile the main player

Install NumPy in the active environment with `python3 -m pip install numpy`. The host needs `libzstd.so.1` for the reference state. On Debian or Ubuntu the runtime package is `libzstd1`.

Use your verified local development inputs. Paths below are relative to the checkout. Keep local data separate from version-controlled sources and do not replace current source files with files from an older development checkout.

| Local input | What the build uses |
| --- | --- |
| `PrivateRestore/receipts/AlphaAnthology.build.json` and `cache/aot/` | The pinned baseline receipt and 1,121 generated files, including the linked boards and native options |
| `PrivateRestore/CurrentNative/alpha3_finisher_sound/` and `PrivateRestore/CurrentNative/upper_finisher_sound/` | Each title's four verified v1.3 sound files |
| `PrivateRestore/CurrentNative/mix/` | Matching `main/`, `sound/` and `mix-aot.json` from one [MIX generation](../tools/prepare_sfz3mix.py) |
| `evidence/anthology_afs_manifest.json`, `cache/anthology/X_DATA.BIN` | Original resource index and data |
| `cache/anthology/system/` | `SYSDATA.dec` and `SLUS_213.17` |
| `cache/oracle/alpha2/original_state.p2s` | Reference state for menu validation |
| `cache/menu/native-options/` | Verified color masks and the Alpha 3, Upper and HYPER frame files |

The [media reference](RC1_2_MEDIA_REFERENCE.txt) identifies supported inputs. The baseline receipt is still required for a v1.3 build. The helper checks the newer sound units and MIX separately. It uses the stage layout header already in the repository. No private MAX layout directory is required.

```sh
python3 -B tools/build_v13.py collection --toolchain "$TC" --check
python3 -B tools/build_v13.py collection --toolchain "$TC" --frontend-only --jobs 4
python3 -B tools/build_v13.py collection --toolchain "$TC" --jobs 4
```

- **Check** lists missing prerequisites and verifies the generated baseline, sound, MIX and frame inputs. It leaves the build directory untouched.
- **Frontend only** is optional. It prepares menu data and build identities and compiles the Windows app, native game, scene composition and opening movie code. It stops before linking.
- **Full build** runs the complete collection recipe. The builder checks cached objects against source, compiler and dependency records. Use the resulting EXE only after the helper prints `Verified` and its digest. Keep the adjacent `.build.json` file private because it records local paths.

The last two commands can regenerate headers and local evidence, including the online build ID. Use a dedicated working copy. Compare the actual build ID in `evidence/online_build_identity.json` before pairing two installations for online play. The [v1.3 reference hashes](../reference/v1_3_release_contract.json) describe the original build.

## Troubleshooting

| Symptom | Action |
| --- | --- |
| The compiler is missing or targets Linux | Set `TC` to the extracted LLVM-MinGW root. Check that its `bin` contains both `x86_64-w64-mingw32-clang` and `x86_64-w64-mingw32-clang++`. |
| The helper lists missing files or reports a digest mismatch | Restore the matching input set and run `--check` again. Keep the original receipts intact. |
| A compiler process runs out of memory | Retry with `--jobs 1` or `--jobs 2`. |
| A rebuild failed and the EXE disappeared | The helper moves any remaining EXE and receipt into an `unverified-*` folder under that target. Fix the first reported error and rerun the build. |
| A build path changed or an old object references missing headers | Move the affected `build/v13/<target>` directory aside and rebuild in a fresh directory. |
| Windows cannot load SDL3 | Put the matching x64 `SDL3.dll` beside `AlphaAnthology.exe` in the test installation. |
| The opening movie is missing | Check `data/menu/SFAA-Intro.mp4` under the installation root and enable **Startup → Video Intro**. See [startup media checks](V1_3_SOURCE.md#development-setup). |

## Other players and release checks

Separate builders handle [MAX](../tools/build_max.py), [Saturn](../tools/build_saturn_windows.py), [Dreamcast](../tools/build_dreamcast_player.py), [NAOMI](../tools/build_naomi_player.py) and [CP Changer](../tools/build_publicity.py). Run each script with `--help` for its own inputs. The [Disc Edition guide](DISC_EDITION_REBUILD.md) describes installation layout and portable player dependencies.

Run these source tests in a fresh checkout.

```sh
python3 -B tests/test_build_v13.py
python3 -B tests/test_release_visual_gate.py
```

In a prepared checkout with the MAX shader cache and a host C compiler, also run `python3 -B tests/build_cache_guard.py`. Its shader test needs the matching manifest and bytecode files under `cache/max/shaders/`.

Compilation and receipt checks establish which files were built. Windows hardware playback, graphics, audio and gameplay still require the [release verification process](BUILD_VERIFICATION.md).
