# Alpha Anthology RC 1.2 Ready-to-Play Edition

1. Extract all six numbered ZIPs into the same empty folder.
2. Open **AlphaAnthologyDisc.exe**.
3. Pick a title, select **Verify Game File**, and choose your original game file. You can also put files in **media** and select **Scan Media Folder** for the title you want.
4. Select **Play** after verification. Keep your files and any referenced tracks available.

The Windows x64 players and prepared runtime are included. One verified PS2 disc covers the PS2 Anthology titles, including Super Gem Fighter Mini Mix and HYPER MAX. The included collection executable carries the chest sprite and VS music fixes. The developer package is for private use with your game media.

| Title or platform | Files to bring |
| --- | --- |
| PS2 Alpha Anthology | USA SLUS-21317 in ISO or CHD |
| PSP Alpha 3 MAX | USA ULUS-10062 v1.00 in ISO, CHD or CSO v1 |
| Saturn Zero 3 | Japan T-1246G V1.002 as multi-track CHD or BIN/CUE with its audio tracks |
| Dreamcast Zero 3 for Matching Service | Japan T1230M V1.002 as CHD or GDI with its referenced tracks |
| NAOMI Zero 3 Upper | Original Japan extracted game image with the matching contents |
| Capcom Power System Changer | Full Japanese Zero or USA Alpha board set in a ZIP |
| GBC, GBA and SNES | Matching cartridge dump, either loose or in a ZIP. SNES also accepts a standard 512-byte copier header. |

Filenames are flexible. A CUE or GDI must still point to its companion files. Choosing a Saturn BIN also works when its CUE is in the same folder and references that BIN. The verifier checks supported game data and revisions. Keep the original game file accessible. Saturn, Dreamcast, NAOMI, CP Changer and the cartridge players use your media at runtime.

If the launcher says **Check installation**, confirm all six ZIPs were extracted together. The package has the original native QSound music for Gem Fighter. The separate optional music packs for other titles follow the Developer Build setup.

## Build this edition

Build the verification-only launcher from the current source with the pinned Windows SDK and toolchain.

```sh
python tools/build_disc_edition.py --ready-edition --compiler /path/to/x86_64-w64-mingw32-clang --work build/rc12-ready
python tools/package_full_anthology.py --rc12-ready --help
```

The package assembler takes the matched six-part private RC 1.2 Developer Build and the media verification record. The standard Disc Edition continues to provide local build inputs through its existing workflow. See `BUILD_VERIFICATION.md` for the Windows desktop checks.
