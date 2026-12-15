# Alpha 3 Upper Anthology: stored 68k state reference

Profile status: **SOURCE_REFERENCE_ONLY_NOT_A_COMPLETE_GAME_PROFILE**.

Donor identity was not checked during this generation.

These addresses are locations in the donor runtime's address space.
They are not physical CPS2 register addresses or permanent mappings
from architectural MIPS registers to 68000 registers.

Source state byte order: `little`.

| Recovered state | Donor storage address | Width in bits | Meaning |
|---|---|---:|---|
| `A0` | `0x70001100` | 32 | Virtual 68000 address-register value recognized by the Upper symbolic lifter |
| `A1` | `0x70001104` | 32 | Virtual 68000 address-register value recognized by the Upper symbolic lifter |
| `A2` | `0x70001108` | 32 | Virtual 68000 address-register value recognized by the Upper symbolic lifter |
| `A3` | `0x7000110C` | 32 | Virtual 68000 address-register value recognized by the Upper symbolic lifter |
| `A4` | `0x70001110` | 32 | Virtual 68000 address-register value recognized by the Upper symbolic lifter |
| `A5` | `0x70001114` | 32 | Virtual 68000 address-register value recognized by the Upper symbolic lifter |
| `A6` | `0x70001118` | 32 | Virtual 68000 address-register value recognized by the Upper symbolic lifter |
| `A7` | `0x7000111C` | 32 | Virtual 68000 address-register value recognized by the Upper symbolic lifter |
| `D0` | `0x70001124` | 32 | Virtual 68000 data-register value recognized by the Upper symbolic lifter |
| `D1` | `0x70001128` | 32 | Virtual 68000 data-register value recognized by the Upper symbolic lifter |
| `D2` | `0x7000112C` | 32 | Virtual 68000 data-register value recognized by the Upper symbolic lifter |
| `D3` | `0x70001130` | 32 | Virtual 68000 data-register value recognized by the Upper symbolic lifter |
| `D4` | `0x70001134` | 32 | Virtual 68000 data-register value recognized by the Upper symbolic lifter |
| `D5` | `0x70001138` | 32 | Virtual 68000 data-register value recognized by the Upper symbolic lifter |
| `D6` | `0x7000113C` | 32 | Virtual 68000 data-register value recognized by the Upper symbolic lifter |
| `D7` | `0x70001140` | 32 | Virtual 68000 data-register value recognized by the Upper symbolic lifter |
| `result` | `0x70001150` | 32 | Stored arithmetic result; recover flags for the specific operation |
| `overflow` | `0x70001154` | 32 | Lifter's overflow state; not a literal 68000 CCR word |
| `carry` | `0x70001158` | 32 | Lifter's carry state; verify carry/borrow and branch lowering |

## Evidence

- SFA3_Upper_CPS2_Source_Checkpoint_09.zip: upper_port/tools/lift_upper_mips.py, G table.
- SFA3_Upper_QSound_Source_09_Checkpoint.zip: native_upper_rebuild/aot/compile_upper.py, source module hash and load address.
- This profile transcribes existing source. It is not an independent binary analysis or a certification of every lifted routine.

## Translation obligations

- Track MIPS temporaries as values, including cached pointer lifetimes across stored A-register updates.
- Preserve partial D-register writes, signed extension, and upper words as required by the source routine.
- Recover condition flags per operation. A result variable alone is not a complete CCR mapping; X is not specified here.
- Validate delay slots, indirect entries, call-clobbered values, and control-flow joins.
- Convert typed scalar byte order and relocate pointers; do not blanket-swap raw graphics, byte arrays, or packed state fields.
- Do not reuse these addresses for another game without independent evidence.
