# Helper validation

**Date:** 30 September 2026 UTC. **Result:** all 17 automated checks passed.

Run from the kit directory:

```sh
python3 -m unittest discover -s validation -v
```

| Utility | Checked behavior |
|---|---|
| Register reference generator | All 19 stored-state rows; first/last group addresses; stated scope; optional matching donor hash; rejection of a mismatched hash and duplicate storage; command-line execution. |
| Fixed-point constant converter | Known positive/negative encodings; four rounding modes and signed ties; signed and unsigned boundaries; overflow errors and explicit saturation; invalid formats and nonfinite values; exact error for a long decimal; actual binary32 input; big-endian binary output; invalid input leaves prior output intact. |
| ROM archive auditor | Complete member reads and digests; explicit expected-member manifest; size/hash/budget mismatches; duplicate and unexpected members; corrupted payload detection; failure exit status. |

These are support-tool checks using selected numeric cases and synthetic archive/module fixtures. They do not test MIPS instruction translation, actual donor identity, runtime SoftFloat parity, game code, sprite ownership, QSound routing, a complete ROM build or physical CPS2 hardware.

The included Upper mapping example was generated from the reference profile. Its addresses and donor hash were transcribed from the named retained project source; this run did not independently recover them from the binary.

The converter's decimal examples produce `00018000` for `1.5` and `FFFDC000` for `-2.25` in the explicit signed 32-bit / 16-fractional-bit format. The binary32 check additionally converts `0.1` to `0000199A` using nearest-even rounding in that format.
