# Alpha Anthology release verification

- Require actual visual verification for every build and a scoped percentage in every project update. Follow [Build verification and release integrity](docs/BUILD_VERIFICATION.md). This applies to developer builds, package revisions and releases.
- Build and ship Windows x64. Validate all archives together in an empty installation directory.
- Run `tools/package_full_anthology.py` for each release. Publish only after it accepts the executable receipts, installed dependencies, carousel, native gameplay, audio, and stage evidence for that build.
- Use the CPS2Recomp camera behavior for the console collection. HYPER and HYPER MAX follow the Alpha 3 display and stage policy.
- In widescreen mode, keep the full viewport. Set camera travel from the original art coverage. Cammy and Dhalsim on Saturn may use the approved original-palette sky treatment in the documented gaps.
- Record actual left, center, and right captures for each stage and edition, including separate day and night variants. Check the background, stage sprites, and super meters together. Carry the reported Saturn defects and MAX Sagat in the verification record until visual evidence closes them.
- Run the Saturn intro through its audio ending. Exercise Start and menu cues through their complete tails. Preserve original audio timing through hidden loading fields.
- Record the build digests and results, then report which checks passed and which remain open. Preserve the matching source, dependency identities, and regression evidence with the build.
- For every fix, update the Git source, private Google Drive backup, current Library source archive, and full Windows developer build. Reopen the saved copies and verify that they identify the same source and executable. Keep the rollback available and record any open platform checks.
