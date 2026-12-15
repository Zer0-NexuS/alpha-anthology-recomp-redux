# RC1.1 Disc Edition rebuild

Read `RC1_1_DISC_EDITION_SETUP.txt` for the supported media and launch routes. This source tree has two distinct Windows targets. The Disc Edition frontend loads and prepares user-selected media. The Saturn Disc Edition player reads the supplied CHD through the existing Mednafen SH7095 and MC68000 runtime, and the native Direct3D 11 renderer.

Install the pinned LLVM-MinGW UCRT toolchain `20261202` and the SDL3 3.4.20 / libsodium Windows SDK under `third_party/RecompHostKit/vendor/windows`. Prepare the system reference files on a build host with a C compiler and the libsodium headers.

```sh
python tools/build_saturn_reference.py
python tools/build_saturn_windows.py --disc-edition --compiler /path/to/x86_64-w64-mingw32-clang --work build/disc-saturn
python tools/build_disc_edition.py --compiler /path/to/x86_64-w64-mingw32-clang --work build/disc-ui
```

The Windows ZIP expects the built `AlphaAnthologyDisc.exe`, `AlphaSaturn.exe`, and Saturn's matching `SDL3.dll`. For release assembly invoke `tools/package_full_anthology.py --disc-edition --help`. The assembly checks the exact executable receipts, the portable emulator dependencies and bezel payloads, and extraction into an empty folder.

For the local PS2 and PSP native build routes, see [the build guide](BUILD.md) and the original media table in the project README. The Disc Edition supplies the extraction step. Later stages still use the project's versioned native toolchain and game inputs.

## Portable emulator sources

The Windows runtime uses the following versions. See [the license notices](../licenses/Handheld/) for the associated source terms.

| Component | Version or revision | Upstream source |
| --- | --- | --- |
| RetroArch | 1.22.2 | [v1.22.2 source release](https://github.com/libretro/RetroArch/releases/tag/v1.22.2) |
| Gambatte | v0.5.0-netlink b14881d | [b14881d](https://codeload.github.com/libretro/gambatte-libretro/tar.gz/b14881d) |
| mGBA | 0.11-205-1cf9aba | [1cf9aba](https://codeload.github.com/libretro/mgba/tar.gz/1cf9aba) |
| Snes9x | 1.63 204ea1c | [204ea1c](https://codeload.github.com/libretro/snes9x/tar.gz/204ea1c) |
| GBA/GBC emulator shaders | LCD3x | [Pinned upstream shader tree](https://github.com/libretro/glsl-shaders/tree/a35069864b4bf30f8c8e740d57206543fb7e745e) |

See `credit.md` for the other original works and dependency notices.
