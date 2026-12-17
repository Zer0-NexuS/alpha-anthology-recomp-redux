> The current service-menu correction and build identities are in [the 17 December verification record](QA_2026_12_17_MIX_SERVICE_MENU.md). This document records an earlier candidate.

# MIX gameplay crash correction — RC 1.2.3 candidate

The new gameplay log stopped at `07E3A8` (`102E`) at field 5248. The earlier title/state callback repair did not cover this route. Ordinary Ryu/Ken quarter-circle punch inputs reproduced the exact missing handler before the correction.

The native generator now covers 25 original bounded dispatch tables, including the full 38-entry projectile table, the entire 36-slot effect table beyond its six reserved entries, and all fourteen 32-entry character function tables. Its compiler-switch audit accepts signed offsets to shared states before the table, including tables whose states all precede it. All 9,057 pinned targets must appear in the generated native table. The original five game-media fingerprints and bytes are unchanged; both guest CPUs retain strict native execution.

Expanded testing also exposed missing handlers `0BBF2C`, `045532` and `059318`. These were corrected before this candidate was packaged. The generator rejects missing handlers, truncated effect tables, omitted character tables and an older generated cache. No missing-code exception is suppressed and no interpreter fallback is enabled.

Verified on the native development host:

- 120,000 cold/title/attract fields with zero interpreted instructions. `045532` executed 550 times; `059318` executed 11 times.
- 12,000 interactive fields in each aspect, exercising projectiles, uppercuts, reverse quarter circles, charge moves, double quarter circles and jumps. The reported projectile handler and the additional effect handler execute in both runs.
- All 28 retained MIX stages, five poses per stage, plus ten cold/attract captures. All 150 images are pixel-identical to the preceding audited captures.
- Both Alpha 3 lethal-super routes, all 37 HYPER MAX names, sixteen actual native VS result cases and eight human-side/outcome audio routes pass. The outcome music tails contain no silent fields.
- 132 retained shared stages were freshly recaptured. Gem Fighter passes all eight stages in both aspects; its two VS routes deliver music commands `0C` and `0F` with 459 consecutive non-silent measured fields after each music ingress.

Current Windows collection executable SHA-256:

`a5e60de329d17addfd6b27742da7ead4029ede114e456b8d0f02896f5f9992fb`

Current native core: `23efc24391ee81279bf6684822aa3ded6651f114be25bc9592b1d3d1cf13a9de`.

Current captured-regression producer: `c688d2faacb9d9b76b4600cdd61372f76c3a78f0e4fef80413566eb777011631`.

The unchanged Saturn, MAX and Publicity Windows players retain their verified component hashes and current transitive-input guards. The matching source/cache and delivery inventories identify all retained components independently. Development captures do not constitute execution of the Windows GPU/device path; this remains a candidate with release promotion held. The separate HYPER MAX line and Saturn edge/string reports are not declared fixed by this MIX correction.
