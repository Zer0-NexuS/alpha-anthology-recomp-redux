# Street Fighter Zero 3 MIX v0.31

MIX occupies the reverse face of Alpha 3 in the carousel. Focus the Alpha 3 logo and tap a controller’s Start button three times within 1.5 seconds. On a keyboard, Tab or Shift+Enter works in the same slot. After the flip, use the existing Confirm action. The same gesture flips the card back. MIX is available when the optional native program, the five matching media files and the supplied logo are installed.

The supplied v0.31 media uses CPS2Turbo. Both guest CPUs compile ahead of time. The arcade board’s native raster is 416×234. The 4:3 option fits that raster inside a 4:3 viewport and keeps the complete HUD and artwork. Integer scaling and the collection’s filters use the same raster. The board keeps original Start button actions during the game. Home, Esc and Guide open the collection pause menu.

MIX keeps its own display settings, controller bindings, states and arcade EEPROM. Arcade Settings and Records opens the original test menu for configuration, game data, and its sound and voice test. In the test menu, use P1 Up or Down to move and Light Punch to select. The project’s default Free Play setting applies at the title screen.

## Prepare and build

Use the same RC 1.2 owner build inputs listed in `BUILD_INPUTS_RC1_2.json`. Extract the supplied 7z first, or pass a ZIP or extracted directory. Member names may vary. The tool identifies each required file by its length and SHA-256. Recompilation must match the exact supported program and sound inputs.

```sh
python tools/prepare_sfz3mix.py --media /path/to/mix-files \
    --runtime-data /path/to/install/data --icon /path/to/icon.png \
    --native-out /path/to/built-mix
python tools/rebuild_rc12_collection.py --compiler /path/to/x86_64-w64-mingw32-clang++ \
    --work /path/to/windows-build --mix-aot /path/to/built-mix
```

For a player that already contains MIX and its logo, supply the media by running the first command with `--media` and `--runtime-data`. The five verified files can also be placed directly in `data/sfz3mix` under their original names. The Ready Edition stores the collection’s data in `runtime/collection/data`.

The build validates both generated CPU outputs against their receipt and checks every pinned RC 1.2 generated input. Keep user media, prepared graphics and generated native code in private build storage. The public tree carries the preparation code, input fingerprints and entry points.

## Visual verification

`AlphaAnthology.exe --verify-mix Verification/MIX` runs the carousel gesture and launches a scripted arcade match. It captures the flip, title, character select, VS and gameplay in 16:9, 4:3 fit and integer scaling. It also checks sound output, save-state round-trip and zero interpreted instructions. The command uses the deterministic capture renderer. The Windows D3D11 play-through and stage matrix follow the release verification guide.

Development checks exercised 26 stage IDs using the native combat code and a QA hook that selects the stage at the original dispatch. Each stage has three captured fields. Twenty-two routes produced three different horizontal camera readings. Four produced two. The sampled fields establish stage entry and rendered output. Camera endpoints, extended flicker checks, Windows D3D11 and a live peer match are release checks. A dedicated collection Training mode still needs a MIX-specific implementation.
