# RC 1.2.3 developer hotfix

RC 1.2.3 updates AlphaAnthology.exe, AlphaPublicity.exe and AlphaSaturn.exe.
Extract the hotfix into the existing RC 1.2 developer folder with the collection
closed. Replace the three matching files. The full developer package includes
all three updates and the complete game and music payload.

| Reported problem | Correction |
| --- | --- |
| Alpha 3 exits after a Super Combo finish | Compile the original sound routine at 0x0CA4 and its linked entry. The baseline sound dispatch remains covered. |
| MIX exits at the title | Close the original cold title, ranking and attract paths in the MIX v0.32 native entry set. |
| Saturn MAX meters reverted to yellow | Restore the verified gradient-meter player with SHA-256 a2d1cf99e1eb7941598b098d7b6013cf570098a26f8b21b76a6f69fe3f528a7a. Select Alpha 3 MAX under Enhanced Option and Power Meter. |
| Publicity super KO exposes the stage through the effect | Fit the original effect plate across the wide viewport. The native GPU and reference renderer use the same sampling rule. |

The verification folder records actual captured frames, replay results,
media identities and executable identities. Development playback uses Linux.
The Windows executables are cross-built for Windows 10 and 11 x64.
Target Windows GPU gameplay verification remains pending.

Run tools/verify_release_inventory.py against the manifest and an empty-folder
extraction. It checks every installed file and rejects extra executables and
stale component identities. The packager also checks the approved player
contract before accepting an installation. The original RC 1.2 archive set is
the rollback.

For development and testing purposes only.
