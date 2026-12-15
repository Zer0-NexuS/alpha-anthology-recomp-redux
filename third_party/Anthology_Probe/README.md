# Anthology behavior-interpreter experiment

This experiment tests the proposed approach of recovering behavior by interpreting the extracted native instructions. It does not produce a playable ROM or character definitions.

The 36-byte routine at file offset 0x4710 is identical in the extracted base Alpha 3 and Upper modules. A small scalar MIPS interpreter executes its original bytes, including the return delay slot. The memory effect was reduced to:

```c
mem8[mem32_le[0x70001018] + 0x20] &= 0xfe;
```

All 256 possible input byte values were checked. Each invocation performed exactly one byte write with that result, and left every other initialized memory byte unchanged. Its role in the game has not been identified, and it has not been matched to a specific routine in the stock CPS2 program. The probe's instruction subset is explicitly limited; unsupported instructions fail.

This establishes that one routine's behavior can be recovered and verified this way. It does not establish that every Upper routine uses this subset, that complete character definitions can be extracted automatically, or that an intact 68000 program is preserved. The presence of native MIPS code likewise does not by itself rule out a CPS2-derived execution model.

The broader route is to map the runtime's guest state and calls, lift code and data into a common representation, compare the base game to the original CPS2 behavior, recover Upper's changes, and emit/link 68000-compatible code and data. That avoids inventing behavior. CPU semantics, state mapping, external runtime calls, tables, branch targets, and flags still require verification.

Run with Python 3, standard library only:

```sh
python probe_shared_routine.py Alpha_3_Upper_Extracted_Data.zip
```

The tested module hashes and the experiment's limitations are recorded in result.json. Original game binaries are not included in this archive.
