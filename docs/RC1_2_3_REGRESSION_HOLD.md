# RC 1.2.3 regression hold

The December 16, 2026 user report remains open: right-side backgrounds in every
widescreen edition, missing prior screen alignment fixes, and RC 1.1 in the
Windows title bar. This checkpoint is development work, not an accepted release.

## Repairs built

The saved main player already contained RC 1.2.3. The shared version header
selected RC 1.1 for the other build configurations. Publicity also had a separate
RC1 window/log label. Both now use one unconditional RC1.2.3 definition.
Fresh Windows x64 builds of AlphaAnthology, AlphaMax, AlphaSaturn and
AlphaPublicity passed content-bound link verification and the binary label check.
Their actual Windows title bars and gameplay have not been exercised here.

The current MAX generator had lost Source190's alternate stage-prop drawing
and Source191's bounded Sakura truck-shadow underlay. Those two changes are
restored within the current camera, plane and sprite-follow implementation.
The later Sagat, Cammy and Dhalsim framing code is retained. Recompiling MAX and
Saturn shaders reproduced the retained shader headers exactly.

Original-controller Sakura replays now identify choice 15, internal stage 13,
battle screen 2/phase 3. Across fields 4750..5600 and 6100..6500, all 1,252 paired
4:3 frames are identical before and after. The widescreen comparisons show
restored prop drawing at the camera crossing. These are Linux native raster
reference captures, not Windows GPU evidence. The truck underlay did not
produce an additional visible change in these samples; its specific prior
failure route and the remaining stages still require verification.

The old MAX audit used a startup route that no longer reached the requested
stage. It now runs the player's boot save-loading step, selects the stage while
the selector is active, and rejects the wrong mode, stage or battle phase.
Failed selection/random-stage attempts are excluded from stage acceptance.

## Release safeguards

The old RC1.2.3 packager explicitly accepted Linux-only evidence with the
Windows GPU gate open. It now rejects it. Production packaging requires:

- Exact Windows executable hashes and source tree, with no open regressions.
- Every retained stage and region in both 4:3 and 16:9, reviewed left/center/right
  PNGs and motion clips, plus the prior title/select/VS/result/pause alignments.
- Arcade maps, Saturn profiles and Alpha 2-family grass transitions.
- Separate Alpha 3 super, MIX title/attract, Publicity super and Saturn meter checks.
- The actual title bar and actual hardware backend: Direct3D11 for the collection,
  MAX and Saturn; Vulkan for Publicity.
- Each capture's player/source/scenario/aspect/position and runtime frame. The
  same evidence path cannot be reused for another audit scenario.

Gem Fighter and MIX are included. NAOMI and Dreamcast retain their existing 4:3
scope. Named PNG capture plans now work on Windows, and --capture retains the
production Direct3D11 path instead of silently selecting SDL software rendering.
The new release gate has 14 passing focused tests. The production packager also
rejects the actual prior Linux-only RC1.2.3 verification record before archiving.

## Rebuild and backup integrity

All 7,657 original source/cache hashes and all 28 original full-build volume
hashes passed. Fresh assembly matched 2,814 installed files including the two
assembled CHDs, without extra files. These inventory results are not visual QA.

The source/cache backup omitted the original anthology AFS manifest, the Saturn
native sound corpus and shader compiler/cache prerequisites. The retained AFS
input was restored. The private RC1.1 rebuild ZIP was recovered from its three
Drive parts and matched its saved SHA-256. All 109 recovered Saturn sound source
files matched the historical build input records. Fresh rebuilds used the
retained Mednafen main CPU and native AOT sound configuration, without migrating
old object files. Restore these private inputs before rebuilding Saturn.

The original RC1.2.3 installation and archives remain the rollback. Existing
Alpha 3/MIX crash fixes, Gem Fighter chest/VS audio fixes and Saturn MAX meter
support remain in source. Neither this source checkpoint nor successful
compilation closes the user's collection-wide Windows regression report.

The retained launcher pinned the previous main/Publicity/Saturn hashes and did
not verify MAX. Its component checks now cover all eight current EXE/DLL entries
while retaining the original media assembly. Production packaging rejects a
stale, missing or duplicated launcher digest; MAX is an explicit replacement
component. The original release contract remains the rollback inventory until
target Windows acceptance permits promotion of a new release contract.
