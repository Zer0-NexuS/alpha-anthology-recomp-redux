# Street Fighter Alpha Anthology RC1.1 source

RC1.1 Disc Edition is a Windows x64 fan project. This checkout contains the Anthology launcher and player source, build scripts, and tests. Use your own matching game media when preparing local inputs.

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

Read the [Disc Edition setup guide](docs/RC1_1_DISC_EDITION_SETUP.txt) for accepted formats, import outputs, and player requirements.

The [build guide](docs/BUILD.md) describes local source dependencies and the native player targets. The [Disc Edition build guide](docs/DISC_EDITION_REBUILD.md) lists the Windows launcher and Saturn build commands. The Saturn Disc Edition player uses the Mednafen SH-2 core and reads the CHD at runtime. The PSP tools generate the PAC report from the player's ISO and verify it against a pinned digest.

See [credits](credit.md), the [fan project disclaimer](DISCLAIMER.md), and the [component license notices](licenses/).

## Source provenance

The Ed25519 signature in `SOURCE_PROVENANCE.json` authenticates the aggregate SHA-256 of this public checkout. The watermark in `src/source_provenance.inc` credits Jayde SheLion (Alpha Anthology Dev) for the project integration. The third-party contributions retain their original notices.

Verify a fresh checkout or extracted source archive with the release key fingerprint below.

```sh
python -m pip install cryptography
python tools/verify_source_provenance.py . --fingerprint 4c081806d434d1cc05aa6b88b23bcb84ac76422a3aeb0b479b1fe54b3f23be1d
```
