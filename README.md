# Street Fighter Alpha Anthology v1.3

A Windows x64 fan project with the Alpha series, Super Gem Fighter Mini Mix and HYPER Street Fighter Alpha MAX. Pick widescreen or classic 4:3 on supported games and play compatible peer-to-peer matches with rollback.

## Revision 1.3

- Set fullscreen startup and intro playback from the selector. Use **Alt+Enter** in the UI and games.
- Save Fill and any combination of five video filters per game. Widescreen and Fill automatically hide the bezel.
- Updated widescreen stage coverage, HUD composition, HYPER MAX presentation, super finishes and Dreamcast English dialogue.

Read the [v1.3 changes, build inputs and test results](docs/V1_3_SOURCE.md). This is a source update. Windows hardware verification and release approval remain open. The [reference hashes](reference/v1_3_release_contract.json) identify the original Windows build.

## Build v1.3 for Windows x64

Follow the [build guide](docs/BUILD_V1_3.md) to set up LLVM-MinGW and run the [Python helper](tools/build_v13.py). The `launcher` target builds the disc import UI with the public source and libsodium SDK. The `collection` target builds `AlphaAnthology.exe` with SDL3 and the verified local development inputs. Use `--check` to see what is missing before compiling.

## Earlier RC 1.2.3 regression candidate

MIX service-menu crashes in System Configuration, Memory Check and Save & Exit are corrected. The [current service-menu verification record](docs/QA_2026_12_17_MIX_SERVICE_MENU.md) identifies the Windows EXE, native menu tests and all 150 matching stage/startup frames. The earlier MIX gameplay and HYPER MAX corrections remain included. Use the matching source/cache and Windows candidate together; the separate HYPER MAX line and Saturn edge/string reports remain under investigation.

## RC 1.2.3 hotfix

Alpha 3 and MIX startup crashes, the Saturn gradient-meter component and the Publicity super KO effect are covered in the [RC 1.2.3 notes and verification](docs/rc1.2.3/README.md). The complete developer package carries the current component contract and file inventory.

## Gem Fighter Battle Update

This checkout includes the later battle source patch for 4:3 and 16:9 background flicker, scrolling and tile gaps. See the [battle checkpoint and current test status](docs/rc1.2/GEM_FIGHTER_BATTLE_UPDATE.md) and the [build verification rules](docs/BUILD_VERIFICATION.md). The original six-archive RC 1.2 release remains the installation baseline for the separate Battle Update.

## RC 1.2 in play

**Gem Fighter** restores the original 4:3 intro and transitions to 16:9 at the title. All eight arenas were played through their full widescreen camera travel.

[![Gem Fighter intro, before and after](docs/rc1.2/gem-fighter-intro-4k.png)](docs/rc1.2/gem-fighter-intro-4k.png)

**HYPER MAX** uses Alpha 3 MAX-style gradient health bars, extended in 16:9 with the timer centered. The stock bar dimensions are preserved in 4:3.

[![HYPER MAX health bar comparison](docs/rc1.2/hyper-max-bars-4k.png)](docs/rc1.2/hyper-max-bars-4k.png)

[Watch the title transition](docs/rc1.2/gem-fighter-title-transition.mp4?raw=1) · [See all eight stage comparisons](docs/rc1.2/README.md) · [Read the release notes and game list](docs/RC1_2_RELEASE_NOTES.md)

## Build Your Own Edition for RC 1.2

1. Unzip the Windows download.
2. Open `AlphaAnthologyDisc.exe`.
3. Pick a game and click **Import Game File**. Select your own matching game file.
4. When it says **Ready to play**, click **Play**.

**Start with Saturn, Game Boy Color, Game Boy Advance or Super Nintendo.** These four have players included.

**Local build required** means your game file passed and the card needs its Windows player. Open the [short setup guide](docs/RC1_2_BUILD_YOUR_OWN_SETUP.txt) to see which one. The original NAOMI Upper card runs the Japanese game. Dreamcast Matching Service has partial English localization.

| Edition | Original media |
| --- | --- |
| PlayStation 2 | *Street Fighter Alpha Anthology* USA, `SLUS-21317`. Use `anthology-usa.iso` or a supported `anthology-usa.chd`. |
| PSP | *Street Fighter Alpha 3 MAX* USA, `ULUS-10062`, version 1.00. Use `alpha3-max-usa.iso`. |
| Sega Saturn | *Street Fighter Zero 3* Japan, `T-1246G`, V1.002. Use `zero3-saturn-japan.chd` with the original audio tracks. |
| Dreamcast | *Street Fighter Zero 3 for Matching Service* Japan, `T1230M`, V1.002. Use `zero3-matching-service-japan.chd`. |
| NAOMI | *Street Fighter Zero 3 Upper*. Use the matching extracted `sfz3ugd.bin`. |
| CP System Changer | *Street Fighter Zero / Alpha* CP System Changer set, `sfzch.zip`. |
| Game Boy Advance | *Street Fighter Alpha 3*. Place your dump in `data/gba-alpha3/game.gba`. |
| Game Boy Color | *Street Fighter Alpha*. Place your dump in `data/gbc-alpha/game.gbc`. |
| Super Nintendo | *Street Fighter Alpha 2*. Place your dump in `data/snes-alpha2/game.sfc`. |

The [media reference](docs/RC1_2_MEDIA_REFERENCE.txt) lists exact file formats and checksums. See the [native build guide](docs/BUILD.md) and the [Disc Edition rebuild steps](docs/DISC_EDITION_REBUILD.md) for the build inputs and commands.

See [credits](credit.md), the [fan project disclaimer](DISCLAIMER.md) and the [component licenses](licenses/).

## Source provenance

The source record credits Jayde SheLion (Alpha Anthology Dev) for project integration. This snapshot uses a fresh, one-time Ed25519 key. The signature verifies the checkout against this fingerprint. The [previous signed record](reference/provenance/v1.3_328126a.json) is retained for the parent commit. Run these commands on an unmodified checkout before preparing any local files.

```sh
python -m pip install cryptography
python -B tools/verify_source_provenance.py . --fingerprint f9a392869c1d7b93413a45ed9851f55505409cc0a77f0e112fbe635a6195d247
```

## RC 1.2.3 verification history

See the [original regression review](docs/RC1_2_3_REGRESSION_HOLD.md) and [build verification requirements](docs/BUILD_VERIFICATION.md).

## Earlier MIX gameplay correction

The [MIX gameplay hotfix record](docs/QA_2026_12_16_MIX_GAMEPLAY_HOTFIX.md) covers the reported mid-match crash, complete object/character callback coverage, signed shared-state switches and the 120,000-field regression run. Use the matching dated delivery manifest for the current Windows candidate and source/cache.
