# RC 1.2 Build Your Own Edition rebuild

Read `RC1_2_BUILD_YOUR_OWN_SETUP.txt` for the supported media and launch routes. The Disc Edition frontend loads and prepares user-selected media. The Saturn Disc Edition player reads the supplied CHD through the existing Mednafen SH7095 and MC68000 runtime.

Install the pinned LLVM-MinGW UCRT toolchain `20261202` and the SDL3 3.4.20 / libsodium Windows SDK under `third_party/RecompHostKit/vendor/windows`. Prepare the system reference files on a build host with a C compiler and the libsodium headers. When working from the owner's restored build environment, the existing pinned GPU shader compiler and cache are reused.

```sh
python tools/build_saturn_reference.py
python tools/build_saturn_windows.py --disc-edition --compiler /path/to/x86_64-w64-mingw32-clang --work build/disc-saturn
python tools/build_disc_edition.py --compiler /path/to/x86_64-w64-mingw32-clang --work build/disc-ui
```

The Windows ZIP expects the built `AlphaAnthologyDisc.exe`, `AlphaSaturn.exe`, and Saturn's matching `SDL3.dll`. For release assembly invoke `tools/package_full_anthology.py --disc-edition` with `--setup docs/RC1_2_BUILD_YOUR_OWN_SETUP.txt`. The assembly checks the exact executable receipts, the portable emulator dependencies and bezel payloads, and extraction into an empty folder.

## Locally built players

The [setup guide](RC1_2_BUILD_YOUR_OWN_SETUP.txt) lists the executable and data location for each card. The PS2/PSP disc importer prepares local input files. Building either native player also requires the project's game-specific AOT (ahead-of-time generated code), Windows SDK inputs and original runtime data. The bare source includes the generators and build scripts.

For the PS2 collection, restore the owner cache and original runtime data over the source tree. Run the following from the extracted source. This checks all 1,121 generated inputs against the archived Windows link receipt, then links the collection player.

```sh
python tools/rebuild_rc12_collection.py --compiler /path/to/x86_64-w64-mingw32-clang++ --work build/rc12-collection
```

Install the resulting **AlphaAnthology.exe** and matching **SDL3.dll** next to **AlphaAnthologyDisc.exe**. Place prepared board data under `data/<card>`, including the HYPER MAX program extension and fighter graphics in `data/hyper-max` if using that edition. The HYPER games use their own audio setup.

For PSP Alpha 3 MAX, use `python tools/prepare_max_files.py <owned-psp.iso> --out <install>/data/max/files` for the original files and font preparation. Use the verified PSP build inputs and Windows GPU SDK to run `tools/build_max.py --native-layout --desktop --windows`. The script's `--help` lists the compiler, SDL3, libsodium and PSP SDK inputs. Install **AlphaMax.exe** and the matching runtime files in the locations in the setup guide.

For the owner's exact archive identity and toolchain SHA-256 see `BUILD_INPUTS_RC1_2.json` at the source root. Public code and owned-disc import are available from this tree. A full native build from an ISO alone still needs the local generation inputs described above.

## Portable emulator sources

The bundled runtime and cores are the verified files from the RC1.1 Windows data archive. The core identifiers below are embedded in the shipped DLLs. Their license texts and the original bezel attribution are in `data/handheld/retroarch/licenses` inside the Windows ZIP.

| Component | Version or revision | Upstream source |
| --- | --- | --- |
| RetroArch | 1.22.2 | [v1.22.2 source release](https://github.com/libretro/RetroArch/releases/tag/v1.22.2) |
| Gambatte | v0.5.0-netlink b14881d | [b14881d](https://codeload.github.com/libretro/gambatte-libretro/tar.gz/b14881d) |
| mGBA | 0.11-205-1cf9aba | [1cf9aba](https://codeload.github.com/libretro/mgba/tar.gz/1cf9aba) |
| Snes9x | 1.63 204ea1c | [204ea1c](https://codeload.github.com/libretro/snes9x/tar.gz/204ea1c) |
| GBA/GBC emulator shaders | LCD3x | [Pinned upstream shader tree](https://github.com/libretro/glsl-shaders/tree/a35069864b4bf30f8c8e740d57206543fb7e745e) |

See `credit.md` for the other original works and dependency notices.
