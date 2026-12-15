# Street Fighter Alpha Anthology RC1.1 credits

## Original games and art

- **Capcom and the original development teams** created *Street Fighter Alpha / Zero*, *Alpha 2 / Zero 2*, *Alpha 2 Gold*, *Zero 2 Alpha*, *Alpha 3 / Zero 3*, *Alpha 3 Upper / Zero 3 Upper*, *Hyper Street Fighter Alpha*, *Alpha 3 MAX*, and *Super Gem Fighter Mini Mix*. This includes the original character designs, stage art, animation, interface, sound effects, music, and trademarks, and the PlayStation 2 *Street Fighter Alpha Anthology* collection. The original artists, designers, composers, and developers are credited in each retail edition.
- **Capcom and the original platform-port teams** made the CP System Changer, Sega Saturn, Dreamcast Matching Service, NAOMI, PSP, SNES, Game Boy Advance, and Game Boy Color editions used by this project. The NAOMI and Dreamcast game data come from their own editions. Eagle, Ingrid, Maki, and Yun in HYPER MAX draw on the PSP roster.
- **The Alpha Anthology project and its testers** supplied the Anthology integration direction, interface artwork, HYPER MAX logo, 4:3 bezel, menu music file, controller and widescreen requirements, and hands-on regression reports. The composer and recording credit for the separately supplied menu track were unavailable in the source records. RC1.1's music-free download omits that track.
- **Lemongrwab** created the Saturn English translation 3.0b, Western Names edition. **Prime Retro Gamer** playtested it. The translation's supplied credits also acknowledge Claude Opus assistance. See `data/saturn/ENGLISH_TRANSLATION_CREDITS.txt` in the owner build.

## Recompilers, platform work, and technical references

| Source | Contribution |
| --- | --- |
| [CPS2Recomp and SFA2 Recomp](https://github.com/tmcleroy/cps2recomp), Tommy McLeroy and contributors | Native CPS runtime, M68K and Z80 translation, graphics and sound work, and Alpha widescreen camera and display rules. The CP Changer player uses its own pinned CPS2Recomp source. |
| [HSFA](https://github.com/Rickow/HSFA), Rickow and contributors | PS2 Anthology to CPS2 M68K recovery, HYPER and MAX character porting references, and verification tools. The upstream HSFA repository records further contributors. |
| [SaturnRecomp](https://github.com/sonsegajp/SaturnRecomp), sonsegajp and contributors | Saturn platform, disc, graphics, and sound interfaces and SH-2 toolchain references. |
| [Mednafen](https://mednafen.github.io/), Mednafen contributors | Version 1.32.1 SH7095 interpreter used by the Saturn player. |
| [PSPRecomp](https://github.com/sp00nznet/psprecomp), sp00nznet and contributors | Allegrex code generator and PSP runtime. |
| [a3mx](https://gitlab.com/theweathervane-group/a3mx), The Weathervane Group and contributors | PSP Alpha 3 MAX decompilation and source-level display, character, and stage references. |
| [Street Alpha 3 Dreamcast Recomp](https://github.com/irnutsmurt/Street-Alpha-3-Dreamcast-Recomp), irnutsmurt, and DreamRecomp contributors | Dreamcast Matching Service and SH-4 reference work. DreamRecomp's local notices cover the Dreamcast and NAOMI players. |
| [PPSSPP](https://github.com/hrydgard/ppsspp), Henrik Rydgård and contributors | PSP reference testing, PGF font handling, and ATRAC3 and ATRAC3plus decoder sources. |
| [PCSX2](https://pcsx2.net/), [FinalBurn Neo](https://github.com/finalburnneo/FBNeo), and [MAME](https://www.mamedev.org/) contributors | Platform behavior and reference captures. The CPS2 cipher and QSound notices credit Paul Leaman, Andreas Naive, Nicola Salmoria, Charles MacDonald, superctr, and Valley Bell. |
| Project's Anthology Probe, CPS2 MIPS Translation Kit, MAX PSP Mapping, and HYPER checkpoints | Asset formats, entry-point recovery, sprite and stage measurements, and native regression fixtures. Their source maps and local notices are under `third_party/` and `reference/`. |

## Runtime libraries and development tools

- **Recomp HostKit contributors** and the project's supplied **Rollback Arena** integration provide shared menu, input, and network infrastructure. **SDL contributors** provide SDL3. **Frank Denis and the libsodium contributors** provide cryptography. **Microsoft** provides the Windows and Direct3D 11 platform interfaces.
- **Libretro and RetroArch contributors** provide the handheld and SNES frontend. **endrift and mGBA contributors**, **Sinamas and Gambatte contributors**, and **Snes9x contributors** provide the respective cores. Refer to the core notices shipped with the matching runtime.
- **Romain Tisserand and libchdr contributors**, **Jean-loup Gailly and Mark Adler** (zlib), **Yann Collet and Zstandard contributors**, **Igor Pavlov and LZMA SDK contributors**, **Rich Geldreich and miniz contributors**, **Aaron Giles** (ymfm), **David Reid** (dr_mp3), and **Xiph.Org** (Opus, Vorbis, and Ogg) provide or document compression and audio support used across the runtime and its source references.
- **Martin Storsjö and LLVM-MinGW contributors**, the **LLVM/Clang/lld** and **MinGW-w64** teams, **GNU GCC/G++** contributors, and **WineHQ's vkd3d contributors** provide the toolchains and offline Direct3D shader compiler. **Python**, **NumPy**, **Pillow**, and **FFmpeg** contributors provide asset, validation, and audio tooling. **Jeremy Tribby** created Barlow Condensed. **Noto contributors** are credited in HostKit's font notices.

The source and owner build include the available license texts and component notices. The vendored sources retain their original license terms and attributions. See `DISCLAIMER.md` for the project's release statement.
