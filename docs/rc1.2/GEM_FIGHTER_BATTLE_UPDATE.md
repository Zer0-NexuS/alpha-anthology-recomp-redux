# Gem Fighter Battle Update source checkpoint

This checkout carries the exact six-file source patch delivered with the RC 1.2 Gem Fighter Battle Update. Start here for source work on the battle fix. Use the original RC 1.2 commit `ba6000883145a507a70b692dde93a7a893bbbe78` and its corresponding-source archive for the unpatched baseline.

## What the update changes

The battle patch stabilizes tile-page selection and scrolling in 4:3 and 16:9 and uses the available original layers to cover widescreen gaps. It includes the Gem Fighter native regression changes. The saved test report identifies 30,080 battle fields across eight stages in both aspect modes, 81 matching intro/title fields and passing current and legacy save tests. The preserved 4:3 Forge jump-limit sliver remains visible.

The captures came from the native game core on the Linux development host. The recorded Windows x64 executable passed its link, dependency and clean-install checks. Windows desktop playback remains open. The source checkpoint adds documentation and source provenance alongside the original six-file code patch. It does not create a new game executable.

[Original battle check record](gem-fighter-battle-checks.json) · [Build verification requirements](../BUILD_VERIFICATION.md)

## Build identity

| Artifact | SHA-256 |
| --- | --- |
| Stock RC 1.2 `AlphaAnthology.exe` | `8601afc372df79f101cfbde8ff2ac82ccc5865dd6990131a4fd2476029392a6e` |
| Delivered Battle Update `AlphaAnthology.exe` | `1d9e848b465ddba5d5eaa6bc2f0f4e0e8cb12e2d981ac66e00651de0647ca79f` |
| Original Battle Update ZIP | `9ea06ba919bab0c07d3d91e63abb29823f4b63213d2e2fc6ce7895a1ef42ad42` |
| Original source patch | `a24c4a44dfc6c2f8352760d5c36f42187c142101c8d436384c878edf66aa0825` |

All six updated source files match the SHA-256 values in the original check record. To reproduce the delivered source overlay exactly, apply the original patch to the pinned baseline. For development on this checkout, the patch is already applied. Restore the pinned owner inputs and run `python tools/rebuild_rc12_collection.py --compiler /path/to/x86_64-w64-mingw32-clang++ --work build/rc12-battle`. Hash and test any rebuilt executable independently. For installation, use the matching full RC 1.2 runtime and preserve its original EXE for rollback.

## Evidence archive integrity

The retained 1080p60 all-stage video matches its checksum in the original check record. The retained 11-page visual audit names the same battle executable and shows the before/after captures. Its PDF SHA-256 is `ff503b407c0bd2d3d7bfd90f43fb3956ad7f3b1750582428337864b111e12e73`, while the original check record names `f28e21dd8e70f545828ef67e34569afea63b5c58c213ceca00d0fe02bc0404a0`. Preserve that distinction. The original check record remains byte-exact.
