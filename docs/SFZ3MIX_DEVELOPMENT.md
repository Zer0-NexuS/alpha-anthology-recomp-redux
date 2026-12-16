# Street Fighter Zero 3 MIX v0.32

MIX occupies the reverse face of Alpha 3 in the carousel. Focus the Alpha 3 logo and tap a controller’s Start button three times within 1.5 seconds. On a keyboard, Tab or Shift+Enter works in the same slot. After the flip, use the existing Confirm action. The same gesture flips the card back. MIX is available when the optional native program, the five matching media files and the supplied logo are installed.

The supplied v0.31 media uses CPS2Turbo. Both guest CPUs compile ahead of time. The arcade board’s native raster is 416×234. The 4:3 option fits that raster inside a 4:3 viewport and keeps the complete HUD and artwork. Integer scaling and the collection’s filters use the same raster. The board keeps original Start button actions during the game. Home, Esc and Guide open the collection pause menu.

MIX keeps its own display settings, controller bindings, states and arcade EEPROM. Arcade Settings and Records opens the original test menu for configuration, game data, and its sound and voice test. In the test menu, use P1 Up or Down to move and Light Punch to select. The project’s default Free Play setting applies at the title screen.

Open **Training** from the revealed MIX card or from a paused MIX game. Both sides use the original character selector. P2 can select with their own controls. Hold P1 Start and use P1 directions or attack buttons to select for P2 with one controller. Training keeps the clock at 99 and replenishes health. Pause to set P2 to Idle, Guard, Crouch Guard, or Player 2, reset the current fight, or choose fighters again. Return to Arcade resumes the previous Arcade session with its original records and state.

## Prepare and build

Use the same RC 1.2 owner build inputs listed in `BUILD_INPUTS_RC1_2.json`. Supply MIX v0.32 as an extracted directory or ZIP. Extract a 7z before invoking the tool. Member names may vary. The tool identifies each required file by length and SHA-256. The v0.32 68000 program and first graphics bank have different fingerprints from v0.31.

```sh
python tools/prepare_sfz3mix.py --media /path/to/mix-files \
    --runtime-data /path/to/install/data --icon /path/to/icon.png \
    --native-out /path/to/built-mix
python tools/rebuild_rc12_collection.py --compiler /path/to/x86_64-w64-mingw32-clang++ \
    --work /path/to/windows-build --mix-aot /path/to/built-mix
```

For a player that already contains MIX and its logo, supply the media by running the first command with `--media` and `--runtime-data`. The five verified files can also be placed directly in `data/sfz3mix` under their original names. The Ready Edition stores the collection’s data in `runtime/collection/data`.

The carousel uses the same version label as the media preparation tool and its generated-code receipt. The build validates both generated CPU outputs against that receipt and checks every pinned RC 1.2 generated input. Keep user media, prepared graphics and generated native code in private build storage. The public tree carries the preparation code, input fingerprints, stage audit hook address, and entry points.

## Visual verification

`AlphaAnthology.exe --verify-mix Verification/MIX` runs the carousel gesture and launches a scripted arcade match. It captures the flip, title, character select, VS, Training and gameplay in 16:9, 4:3 fit and integer scaling. It checks sound output, an Arcade save-state round trip, P1-only fighter selection, the Training clock, round reset, Arcade restoration and zero interpreted instructions. The command uses D3D11 on Windows and SDL software rendering on the Linux development host.

The stage audit uses the 28 IDs from the v0.32 two-player selection table. A QA-only hook sets the requested ID at the original stage dispatch. The fighters walk to both walls using the game's own movement and camera. The audit checks the center and both native stops, captures each position in both aspect modes, and records native pixels during center, scrolling, and wall jump and attack windows. Review the build's evidence manifest for the captured platform and release status.

Use `tools/package_full_anthology.py --rc12-mix-candidate` to assemble a Ready Edition candidate over the verified six-part baseline. The new Part 1 carries the current collection player, logo, matching source pointer, and proof. Parts 2 through 6 are inherited by SHA-256, and a clean installation checks each member. The candidate requires your own matching MIX data. Follow `BUILD_VERIFICATION.md` before release promotion.
