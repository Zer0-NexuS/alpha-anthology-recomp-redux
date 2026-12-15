# CPS2 MIPS translation reference kit

Start with **CPS2_MIPS_to_68000_GPT_Workflow.md**. It contains the recommended order of work, source-script inventory, profile requirements, register-state reference, floating-point policy, validation gates, and a reusable GPT task instruction.

The three helper scripts require Python 3.10 or newer and the Python standard library. They generate register-reference notes, convert selected constants, and audit ROM archive bytes. They are support utilities, not a full game translator.

From this directory:

```sh
python3 scripts/generate_register_map.py profiles/upper_register_reference.json --output register_mapping.md
python3 scripts/float_to_fixed.py --width 32 --frac-bits 16 --format json -- 1.5 -2.25
python3 scripts/rom_audit.py path/to/rom.zip --output rom_inventory.json
python3 -m unittest discover -s validation -v
```

No original game bytes or precompiled game/emulator are bundled. Obtain the exact named source archives referenced by the guide when continuing translation work. Preserve their dependencies and verify their identities.
