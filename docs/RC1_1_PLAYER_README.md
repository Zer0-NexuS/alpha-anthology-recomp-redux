# Street Fighter Alpha Anthology (RC1.1)

## Install

Extract both numbered Windows x64 ZIPs into the same empty folder. Run `Start_Alpha_Anthology.cmd`. Keep the `data` folder beside `AlphaAnthology.exe`.

This owner build includes the collection players and their prepared game data. It omits the carousel MP3, the optional HYPER and HYPER MAX audio packs, and the loose PSP Alpha 3 MAX background music tracks. Sound effects and audio authored inside the other games' existing banks or supplied media remain available. HYPER and HYPER MAX run silently on a fresh install. An existing optional audio pack can be restored by copying its own `data` subfolder back to the same location.

| Card or version | Original media used by the player |
| --- | --- |
| Saturn Alpha 3 / Zero 3 | Japanese *Street Fighter Zero 3*, T-1246G V1.002, in CHD format. On the first launch, select your CHD or place it at `data/saturn/game.chd`. Both languages use this disc. |
| Alpha 3 Upper, Dreamcast | Japanese *Street Fighter Zero 3 for Matching Service*, T1230M V1.002, in CHD format. Select your CHD when prompted. |
| Alpha 3 Upper, NAOMI | *Street Fighter Zero 3 Upper* GD-ROM game data, 180,355,072 bytes. Select the extracted game data or place it at `data/naomi/upper/sfz3ugd.bin`. |

## RC1.1 changes

- In the Saturn game, press **Home** or **Esc**, open **Enhanced Option**, and set **Power Meter** to **Alpha 3 MAX**. The default is **Saturn**. The selection is saved across launches for both languages. The option uses MAX placement for the Saturn meter's live graphics and behavior.
- Standard HYPER shares HYPER MAX's 16:9 scene layout and stage movement rules. The standard and MAX cards continue to use their own save locations.
- Saturn Vega and Sodom use bounded parallax for the distant scenery. Sodom's skyline follows the temple opening with up to four pixels of motion within it.

See `Verification/Release_Checks.json` for the checks tied to this build. `credit.md` and `DISCLAIMER.md` accompany the fan project.
