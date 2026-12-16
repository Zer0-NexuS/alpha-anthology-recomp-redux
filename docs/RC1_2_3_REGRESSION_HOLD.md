# RC 1.2.3 regression hold

The user reported widespread widescreen background regressions and RC 1.1
branding on December 16, 2026. The previous release is under regression review.
Its inventory checks do not establish visual acceptance.

The downloaded release has the recorded executable and media hashes. The main
AlphaAnthology player contains RC 1.2.3 branding. MAX, Publicity and Saturn contain
RC 1.1 branding. The shared version header conditionally selected RC 1.1 outside
the MIX build. The repair removes that conditional. Those components must be
rebuilt and captured before distributing a replacement.

The RC 1.2.3 packager previously accepted Linux-only verification with the
Windows GPU gate open. Release packaging now rejects that record. It requires
the exact Windows player hashes, matching source tree, no open regressions,
and reviewed left/center/right PNGs plus motion clips for every retained stage,
edition and region in both 4:3 and 16:9. Gem Fighter and MIX are included.
NAOMI and Dreamcast retain their existing 4:3 scope.

The Windows collection capture path also previously selected SDL software
rendering when --capture was supplied. It now requires Direct3D11 for captures
as well as normal play. Named PNG capture plans are enabled on Windows so
target GPU evidence can be collected without substituting Linux screenshots.
This capture-path change is cross-compiled only until a Windows GPU is available.

The current stage-boundary tables and older reference-test expectations differ.
That difference is an investigation lead, not a confirmed cause of the reported
background regression. No background table has been reverted based on that
difference alone. Existing crash fixes and the recorded rollback are preserved.

Comparison with the retained RC 1.1 source confirmed identical stage-boundary
tables. The recent RC 1.2 Windows build receipts also identify unchanged shared
CPS2 renderer inputs and Alpha 3, Alpha 2 and Gold generated code. These findings
do not close the user's Windows background report.

Fresh rebuild validation found that the source/cache archive omitted
evidence/anthology_afs_manifest.json, which the original menu preparation needs.
The retained input was restored and the menu generation checks passed.
Complete visual evidence can now use additional bounded verification volumes;
the packager no longer assumes all new captures must fit the old 28 volumes.

The restored source/cache passed all 7,657 file hashes. All 28 full build volumes
matched their saved hashes. The 2,812 archived installation entries matched the
release manifest. These are integrity results only. Fresh target Windows
Direct3D11 gameplay and all-stage visual acceptance remain open.
