# RC1.1 source build

The build target is Windows 10 or 11 x64. Start with the [Disc Edition setup guide](RC1_1_DISC_EDITION_SETUP.txt) to identify each supported input. Build the launcher and Saturn player using [Disc Edition rebuild](DISC_EDITION_REBUILD.md).

## Local development inputs

- Use LLVM-MinGW UCRT and the matching Windows SDL3 and libsodium SDK described in the Disc Edition rebuild guide.
- Place local game media and generated files in the paths described in the setup guide. Keep local extraction, recompilation and build outputs in ignored directories such as `media/`, `cache/`, and `build/`.
- Original PS2 asset and program recovery uses the HSFA Python source dependency. Place the matching local HSFA checkout under `third_party/hsfa` so that `src/hsfa` and `scripts/construction` are available to the recovery tools. The project and its license are credited in [credits](../credit.md) and [licenses/HSFA](../licenses/HSFA/).
- Keep the PSP SDK and disc-generated code, font resources and audio inputs in the local build workspace. The main PSP input check is `python tools/verify_psp_inputs.py /path/to/alpha3-max-usa.iso --work build/psp-inputs`. See the [PSP source mapping](../third_party/SFA3MAX_PSP_Mapping/README.md) for its host compiler and media requirements.

## Player entry points

| Target | Build tool |
| --- | --- |
| Disc Edition Windows launcher | `python tools/build_disc_edition.py --help` |
| Linked Anthology player | `python tools/build_board_check.py --help`. Use `--app` and the generated main and sound code paths for the linked collection. |
| Saturn Disc Edition | `python tools/build_saturn_windows.py --disc-edition --help` |
| PSP MAX desktop player | `python tools/build_max.py --native-layout --desktop --windows --help`. Supply the matching compiled PSP runtime and generated game sources. |

The PS2 import extracts the matching Anthology modules and game-data inputs. Each linked title needs its generated native code and runtime data prepared before compiling or launching it. HYPER MAX requires its own generated program and runtime assets.

Use `tools/package_full_anthology.py --help` for release assembly after completing the build and verification. The package checks require the matching executables and local runtime assets.
