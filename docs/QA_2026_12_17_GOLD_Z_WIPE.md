# Alpha 2 Gold widescreen Z transition

The original VS transition writes a Z-shaped mask as palette-27 sprites. The wide compositor previously left that mask at 384 columns while drawing the stage at 512 columns. Both side wings consequently revealed scenery before the original wipe reached them.

The Gold compositor now projects the complete mask across its 512-column view during the original VS wipe phase. The independently banked portrait shadows retain their original size and placement. The phase check excludes the incoming world-map text.

Native verification completed 3,600 fields with zero interpreted instructions. The first 1,245 fields match the baseline's RAM, video RAM and audio hashes. All 27 captured wipe frames match the original mask projected across 512 columns. The other 223 comparison captures are byte-identical.

Evidence: Alpha_Anthology_RC1.2.3_Gold_Z_Wipe_16x9_Evidence.html and Alpha_Anthology_RC1.2.3_Gold_Z_Wipe_Evidence.zip. These are captured development-native output. A fresh link using the production compositor reproduces all 500 comparison pictures and the complete 3,600-field trace byte for byte.

The Windows main executable is 005387a65d667bfe7d95d98d02285aadadaa8d1de366979367cfabdd40789fb5. All 9,073 pinned MIX callbacks are present in its actual PE registry. Of 1,256 recorded Windows objects, 1,254 are byte-identical to the accepted service build; the changed objects are the compositor and the window frontend's automatically refreshed online compatibility fingerprint. All MIX service objects remain identical. All 13 service routes pass a fresh 18,500-field native replay; every captured picture, saved state and field trace matches the preceding working service build.

The preceding published baseline is commit 578c073e81040465442d2d71f89cf273a37f071c and Windows main executable 545622bdd58d9706f5315d8c76f360db879250fa69ca96802fff89c4a94a12cf. The source proof and release contract are refreshed for this candidate. Exact delivery identities are recorded in the accompanying manifests. This change does not promote full Windows GPU/device acceptance or close the separate HYPER MAX, Saturn and MAX reports.
