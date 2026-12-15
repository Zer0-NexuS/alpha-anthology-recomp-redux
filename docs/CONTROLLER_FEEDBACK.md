# Native controller vibration

Each player has an independent persistent vibration switch under Options > Controls. The host watches native combat health and gives a 120 ms damage pulse to the corresponding assigned human player's controller. Pulse strength rises with damage, bounded to 56,000/65,535. Healing, first observation, CPU fighters, menus, reset/load and device changes do not generate false damage pulses. Focus loss pauses play and stops motors. Unsupported hardware is tolerated. Motor output never enters deterministic game state.

Human/COM bytes FF8524/FF8924 are verified against actual recovered instructions at 04D7DE/04D7E4: the configured versus human/COM fields are copied to these player fields. The PA001 combat fixture independently contains human P1 and CPU P2. The feedback observer preserves the entire native snapshot exactly.

All 13/13 SDL virtual-motor scenarios pass: initial observation; each player's hit routing; independent disable; healing; CPU exclusion; noncombat stop; resume priming; expiry; reassignment; shared-device merging; disconnect; unsupported motors. Presentation settings use ALPHA3, read prior ALPHA1/ALPHA2 files, and reject five malformed settings cases. Physical motors and Windows behavior remain unverified. This is a native host feedback adaptation; exact original PS2 vibration waveforms are not claimed.

Rollback integration must emit haptics only for confirmed gameplay. Online play is still unfinished; current feedback is for the local development frontend.
