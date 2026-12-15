# Hyper Street Fighter Alpha — Windows FBNeo, palette update 5

1. Extract this emulator package to a folder.
2. The base game `roms/hsfan.zip` is included. Download **all five** audio ZIPs
   `hsfana01.zip` through `hsfana05.zip` into that `roms` folder. Keep all six
   game/audio ZIPs compressed.
   FBNeo loads the audio archives automatically; no joining is needed.
3. Run `Start_Hyper_Alpha.bat`, or `Start_Hyper_Alpha_Gamepads.bat` for SDL
   controllers. Press Start twice after the title to reach character selection.
4. Configure both players' directions and six attack buttons in FBNeo's input
   menu. The verified default route is two-player versus.

If upgrading an existing install, extract `Hyper_Alpha_Bison_Palette_Fix_05.zip` into
the emulator folder and replace the matching files. The game/audio ZIPs are
unchanged. The launcher saves `Hyper_Alpha.log` and stays open on failure.
See `RUNTIME_OPTIMIZATION.md` for the CPU and audio-loading changes.

On the character grid, hover Akuma and tap Start once to preview Shin Akuma,
or hover M. Bison and tap Start once for his blue violet preview palette. Any punch
or kick then confirms the choice. Tap Start again to return to the normal
selection. Select ALPHA3, then its style and ISM, to play the variants. No
additional label is drawn over Bison's original name. See BOSS_SELECTION_FIX.md.
The portrait and standing sprite use the original Bison artwork. The selection
preview changes only their cloth palette entries, including the warm highlights
at the top and bottom. This preview color is a port adaptation, not an extracted
separate Final Bison portrait. The ALPHA3 match uses the original blue costume.

The normal launchers now use cached x64 game blocks, following the Upper
Build 07 CPU fix. They use the same Hyper game logic and original audio assets.
`Start_Hyper_Alpha_68000.bat` selects the retained 68000 execution path.
The game runs at 59.63 Hz with the existing frame pacing and V-Sync settings.
Voices/effects are prepared before play; music is read in small chunks from
the existing ZIPs and retains its original sample rate and loop points.

## Audio

Original Anthology music, announcer clips, character voices and combat effects
are enabled. All 559 music streams referenced by Hyper are included, with
original loop points. Output is 48 kHz stereo. No dedicated Hyper QSound program
was found in the disc assets, so this build uses the original ADX/Sony ADPCM
backend. It does not substitute Upper music for Hyper requests.

The full FBNeo frontend and ZIP loader are verified against the original
68000 reference using a 5,100-frame Ryu–Ken match. The comparison includes
full guest RAM, CPU state, 17 sampled images and complete audio captures. All
4,608 sound table entries were checked for valid assets and decoding. An
extended run exercised specials, voices and round calls. See AUDIO_VERIFICATION.md.

The previous startup fix was confirmed working on Windows by Jayde. This
runtime update was cross-compiled and tested through the full Linux FBNeo
integration; its Windows display cadence and physical controllers have not
been measured here. The default gameplay path has been tested; other
modes, reset, NVRAM and the inherited debug menus still need wider validation.
This is a custom FBNeo development build, not a stock CPS2 ROM.

The download contains the executable, its runtime DLLs, launchers, source/license
notices, verification records and a short gameplay preview. The base ROM `hsfan.zip` is included; the five `hsfana` audio ZIPs are supplied
separately.
