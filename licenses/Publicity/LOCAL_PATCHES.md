# Anthology PUBLICITY adapter

Pinned upstream: tmcleroy/cps2recomp commit63e9217db4ead83c9458a03bb273c098f71fed81.
Exact fetched file identities are recorded in reference/publicity_upstream.json.
Other Anthology games continue to use their previous toolkit copy unchanged.

- CPS Changer-specific six-button/Start/Select input wiring from MAME's sfzch
  input definition; scoped through Board::cpsChanger.
- Native GPU records observe this game's video-register writes directly,
  including palette uploads and original scanline order.
- PUBLICITY_GPU_ONLY excludes the CPU gameplay raster and reference-comparison
  raster paths from both player targets. Host pause-menu text is ordinary UI.
- Strict CPU paths throw on uncompiled targets. Z80 EI's delay slot is a single
  translated instruction, adapted from the project's validated strict generator.
- RESET is emitted natively with its original132-cycle behavior. The original
  signed DIVS D1,D0 at52A40 is a direct arithmetic helper with56 comparisons
  against the original instruction, including overflow and divide-by-zero.
- Offline generation retains the original USA/Japan operands atF40/F46 by reading
  those immutable operands, after verifying the programs differ only atF41/F47.
  Fixed control-flow and upstream's table/routine closure are compiled offline.
  Guessed data words are hard errors if reached; no runtime decoder is used.
- No upstream game features, emulator frontend, firmware or network service is
  substituted for the Anthology host. Original graphics and sound are loaded from
  the user's checksum-validated archive; they are absent from the player patch.
