# CPS2 MIPS-to-68000 workflow for future GPT projects

**Prepared for Jayde / NEON Bitchi — 30 September 2026 UTC.**

Build a profile-driven command-line pipeline first. Prove it against one retained source and target before adding a desktop drop interface. For a native CPS2 backport, reuse the matching arcade engine and recover the donor's actual differences where the project scope permits that approach. For a complete reconstruction of the Anthology engine, use the broader translation path and explicitly account for its platform services and resource requirements. Reuse verified components rather than translating the console launcher and every shared service afresh.

This guide describes the most efficient route supported by the inspected Upper sources. It is an implementation recommendation, not a measured comparison of every possible translator. The accompanying utilities are working support tools; the general importer and translator described below still need development.

## 1. Define the deliverable before translating

| Target | Efficient approach | Required proof |
|---|---|---|
| Native CPS2 backport | Reuse the corresponding arcade engine, translate donor-specific behavior, convert and link the added data. | Native execution, correct engine bindings, addressable assets, ROM geometry, timing, and the required gameplay paths. |
| Full Anthology-engine reconstruction | Lift the game and required shared-code closure, implement target platform services, compile and link the reconstructed program. | Source-versus-target behavior plus the target board's complete services, memory and resource requirements. |
| Expanded FBNeo board | Reuse the existing broad AOT translation and explicitly supported expansion-board services. | Behavior and timing in the matching modified driver; retain its source and exact revision. |

These targets can share analysis, emitters and resource tools. An expanded-driver release does not establish stock-CPS2 compatibility. A full engine reconstruction should not silently be replaced with an arcade-base backport if the project's agreed scope requires the former.

Distinguish **extraction** from **translation**. Extract original 68000 bytes only if they are demonstrably present. A MIPS executable with CPS2 ancestry can preserve recognizable state and algorithms without containing an intact original 68000 ROM. Translation reconstructs equivalent behavior; it does not recover an original commercial source tree or guarantee the original binary.

## 2. Establish one reproducible baseline

Before changing code, retain the donor archive, decoded module, shared runtime dependencies, matching arcade base when applicable, source checkpoint, build scripts, and target emulator revision. Hash the actual inputs and name their roles. Record file offsets separately from runtime addresses.

Run the existing builder once and compare its output to the checkpoint's recorded ROM-member hashes. A reference to a compiler or a script's success message is not evidence of an identical rebuild. If a dependency is unavailable, report the specific missing file and finish independent inventory and analysis work.

For a PS2 Anthology module, inspect the container header, declared sections, source byte order, load address and dependencies. Decode archives once and cache their immutable contents. Keep original bytes alongside every generated representation.

## 3. Use a game profile instead of hardcoded addresses

Each supported profile should define:

- Source identities, container version, code/data intervals, load address, byte order, and shared runtime identities.
- Entry roots, callbacks, jump tables, dynamic targets and external/platform service boundaries.
- Evidence for virtual 68k registers, flags, actor layouts, field widths, pointer types and call conventions.
- Verified source-helper-to-target-helper bindings and any generated adapters.
- Graphics, palette, composition, animation, collision and audio layouts.
- Target CPU, ROM member/load geometry, memory reservations, physical resource budgets and emulator revision.
- Verification evidence, unresolved dependencies and the exact feature scope of the candidate.

Profiles should store both an interpretation and its evidence: source range, instruction sequence, stock comparison or differential test. A confidence label alone is insufficient. Validate the profile against its source hash before using its addresses. Source-hash checks must be replaced through a deliberate new profile, not removed to make another donor pass.

The bundled `profiles/upper_register_reference.json` is deliberately a **register reference**, not a complete Upper importer profile. It transcribes the inspected source map and identifies the donor module; it supplies no automatic hardware integration.

## 4. Recover the required code and preserve its semantics

Use function entry points and verified callback tables to build the reachable code closure. Add indirect targets as they are resolved; runtime traces can support discovery but cannot prove that unobserved paths are unused. Reachability can reduce work compared with blindly treating every aligned word as an instruction. Retain a full-module inventory to catch missing dependencies.

Lift instructions into an explicit representation of operations, values, widths, memory spaces and control flow. The existing emitters provide a practical starting point for the known Upper instruction subset. Ghidra p-code is another analysis representation for processor-independent data flow [1]; a generic MIPS language definition must be checked against the actual R5900 extensions used by the donor.

The translation must preserve:

- Normal and branch-likely delay-slot behavior, including targets captured before a delay-slot write.
- Signed and unsigned arithmetic, sign extension, word/halfword/byte writes, HI/LO and any required wider state.
- Indirect calls, callback tables, return state, call-clobbered temporaries and values surviving control-flow joins.
- Stored virtual register updates and the lifetime of earlier loaded values.
- Per-operation flag behavior, including carry/borrow, raw-sign branches and any used extend flag.
- Typed scalar endianness and pointer relocation; raw bytes and packed fields need their own handling.

Unsupported reachable instructions and missing helpers must remain explicit errors. An emitted block, supported opcode count or complete coverage manifest establishes translation coverage, not semantic equivalence.

The compact native path can remove the donor's virtual-register scaffolding once its meaning is verified. The broad AOT path preserves more donor state and services and can create a much larger program. Choose the path from the target and scope, then measure the result.

## 5. Register mapping: use the stored 68k context

There is no universal permanent table such as `$s0 = D0`. Architectural MIPS registers are temporaries whose meanings depend on the routine and execution path. In the inspected Upper symbolic lifter, the useful mapping is instead the donor runtime's **stored virtual 68000 state**:

| Recovered state | Donor address expression | Stored width |
|---|---|---:|
| A0–A7 | `0x70001100 + 4 × index` | 32 bits |
| D0–D7 | `0x70001124 + 4 × index` | 32 bits |
| Arithmetic result | `0x70001150` | 32 bits |
| Lifter's overflow state | `0x70001154` | 32 bits |
| Lifter's carry state | `0x70001158` | 32 bits |

These addresses come from the `G` table in `upper_port/tools/lift_upper_mips.py` in the CPS2 Source Checkpoint 09 archive. They are donor-state locations, not CPS2 memory-mapped register addresses. The three arithmetic fields are not a literal CCR register, and this reference does not specify X. Verify each arithmetic/branch lowering against its source.

Generate the cheat sheet from an explicit profile so GPT has one reference rather than repeatedly re-discovering offsets:

```sh
python3 scripts/generate_register_map.py profiles/upper_register_reference.json --output register_mapping.md
```

To also check the actual decoded donor's identity:

```sh
python3 scripts/generate_register_map.py profiles/upper_register_reference.json --donor path/to/X_0350.dec --output register_mapping.md
```

The generator checks the supplied profile and optional source hash. It does not analyze the binary to discover or certify a new mapping.

## 6. Floating-point handling: keep semantics first

The efficient initial choice is to reuse the existing SoftFloat support only where the reachable code needs it. SoftFloat is portable C [2]. In the inspected Upper AOT source, `build_softfloat.py` targets `-m68000` and `link_native.py` links the library and `float_math.c`. The latter implements source-specific operand/result and flag handling around binary32 operations. Retain that behavior, not just generic floating arithmetic.

Compilation is not a timing result. Profile actual target execution before replacing operations. When a costly calculation is a candidate for fixed-point, establish its input range, required precision, intermediate widths, overflow policy, rounding and effect on control flow. Verify the replacement at boundaries and through relevant game paths.

**There is no single fixed-point format for every CPS2 field.** A table can already contain fixed-point integers; preserve them rather than converting their bit patterns as IEEE floats. Coordinates, velocities, counters, packed flags and pointers are different types. Convert only a field whose source representation and receiving format have been established.

The bundled `float_to_fixed.py` converts selected constants using exact rational scaling and explicit rounding. Its default overflow policy is an error. Saturation requires `--overflow saturate`. It supports signed/unsigned 8-, 16- and 32-bit fields, reports representation error, reads actual binary32 bytes with explicit byte order, and emits JSON, GNU-style assembly constants or big-endian bytes.

Here is an **example format**, not a declared CPS2-wide convention: a signed 32-bit field with 16 fractional bits. For these exact values, the expected encodings are `00018000` and `FFFDC000`.

```sh
python3 scripts/float_to_fixed.py --width 32 --frac-bits 16 --rounding nearest-even --format json -- 1.5 -2.25
python3 scripts/float_to_fixed.py --width 32 --frac-bits 16 --rounding toward-zero --format asm --output constants.S -- 1.5 -2.25
```

For a selected binary32 table whose format has been independently verified:

```sh
python3 scripts/float_to_fixed.py --input-f32 selected_constants.bin --input-endian little --width 32 --frac-bits 16 --rounding nearest-even --format bin --output constants_be.bin
```

This is offline constant conversion. It does not rewrite runtime arithmetic, relocate pointers, preserve a floating negative zero, or model floating exception flags.

## 7. Convert resources and bind the target engine

Recover typed data and their references before allocating space. Reuse exact donor assets when compatible; reuse native engine helpers only after validating their argument registers, object layouts, field widths, flags and side effects. Track source and destination addresses in a relocation manifest.

For native CPS2 graphics, the renderer must be able to fetch the installed pixels through its actual graphics layout. Host-resident pixels or a larger ZIP do not establish a stock hardware mapping. Protect every known user of a tile, including background maps, animation, HUD and presentation. Transparent or duplicated tiles are not automatically free. Round-trip indexed pixels, palettes and compositions before installing them.

For QSound, preserve sample signedness, byte arrangement, descriptor bounds, bank selection, loop points, commands and sequence routing. Inspect whether the source resources are QSound-ready or belong to a different console audio system. Check the complete sound route; identifying a bank or matching PCM alone is insufficient.

Check code, graphics, sample storage and working RAM independently against the selected target profile. Link native code and relocations before packaging. Code generation that retains the entire PS2 memory model requires an explicitly implemented target adapter; it cannot be treated as ordinary stock CPS2 solely because the compiled instructions are 68000.

## 8. Reuse this source-script inventory

The following names exist in the inspected archives. They are project scripts with dependencies and hardcoded assumptions, not a finished general-purpose converter.

**Archive A:** `SFA3_Upper_CPS2_Source_Checkpoint_09.zip`, paths under `upper_port/tools/`.

| Existing script or group | Best use in future work | Required adaptation or limit |
|---|---|---|
| `lift_upper_mips.py` | Recognize stored virtual registers and produce symbolic expressions. | Exploratory linear lift; code explicitly requires verification of joins, temporaries, delays and field mapping. |
| `draft_native_logic.py`, `draft_guile_object_logic.py` | Reuse patterns for compact 68000 instruction and dispatch generation. | Drafts require the validated bindings and field corrections used by the integration. Do not promote a zero-error draft directly to release. |
| `map_helper_candidates.py`, `map_command_wrappers.py`, `check_command_helpers.py` | Recover helper relationships and exercise candidate bindings. | Candidate structural similarity requires behavioral verification. |
| `check_dispatch_abi.py` | Check indirect entry targets, preserved registers, flags and return stack. | Dispatch verification does not test the invoked state's full implementation. |
| `guile_native_fields.py` | Reference for byte-field mapping and raw-sign branch corrections. | Guile-specific offsets and sites must not be copied into another game without evidence. |
| `build_behavior_constants.py` | Emit typed constants with endian round trips and retained alias spacing. | Pointer tables and dynamic index bounds need their own verification. |
| `build_character_data.py`, `build_guile_spawned_data.py`, `build_guile_graphics.py` | Reference for data relocation, composition conversion and asset placement. | Game/character-specific structures and ownership maps. |
| `build_guile_audio.py`, `qsound_reachability.py` | Reference for QSound allocation, protection and routing. | Validate the new donor's audio format and sequence dependencies. |
| `link_guile.py`, `build_guile_rom.py`, relevant `check_guile_*.py` | Reference for native integration and bounded component checks. | Pin and inspect the actual dependency order; fixtures are not full-game qualification. |

**Archive B:** `SFA3_Upper_QSound_Source_09_Checkpoint.zip`, paths under `native_upper_rebuild/aot/`.

| Existing script or group | Best use in future work | Required adaptation or limit |
|---|---|---|
| `integer_emitter.py`, `lowered_emitter.py`, `shared_emitter.py` | Reuse implemented MIPS/R5900 semantic-lowering patterns. | Extend and test the actual instruction subset required by the new input. |
| `compile_upper.py` | Reference for whole-module block boundaries, coverage and direct targets. | Upper-specific source hash, ranges and hooks; coverage is not parity. |
| `audit_dependencies.py`, `compile_dependencies.py` | Trace and translate shared code, including indirect roots and service boundaries. | Verified shared sections and additional dynamic targets remain profile-specific. |
| `build_softfloat.py`, `float_math.c` | Compile the required scalar floating operations for host or plain 68000. | Preserve source-specific math behavior; profile target cost. |
| `build_units.py`, `link_native.py`, `build_paths.py` | Reference for compilation, compiler-path handling and linking. | Invalidate caches on every semantic/build dependency; target memory layout differs by project. |
| `windows_native09/build_host_archive.py` | Build the existing direct Windows execution path. | Produces host code for that FBNeo integration, not a hardware CPS2 compatibility proof. |
| `run_validation.py` | Reference for deterministic RAM/image comparisons. | The retained script labels external modules as reference execution in the harness; inspect the actual release validator before making whole-game claims. |
| `package_rom.py`, release scripts, matching driver source | Reference for deterministic packaging and matching driver requirements. | Packaging and driver compatibility are independent of source parity. |

Do not copy only one emitter file and expect the pipeline to run. Preserve its imports, source images, headers, helper library, code-generation manifests, compiler and exact driver. Use the retained archive's own build instructions for its original build. Future generic command names should be introduced only after their implementations exist.

## 9. Most efficient order of work

1. **Reproduce the baseline.** Resolve input identities, dependencies and build tools once.
2. **Choose the target and profile.** Record the engine scope and physical or expanded board requirements.
3. **Prove one complete vertical slice.** Recover a real donor routine, its data and calls; compare its execution; integrate and exercise it in the target. A small complete path resolves architectural uncertainty sooner than generating an unlinked whole program.
4. **Generalize the working slice.** Move addresses and layouts into profiles, add callback/data closure, then cover the required behaviors and resources.
5. **Measure allocations and target cost early.** Resolve insufficient memory, incompatible graphics access or timing before importing the remaining content.
6. **Build and validate the candidate.** Preserve exact evidence for each feature and the output hashes.
7. **Add the desktop interface.** Drop input → select known profile and target → analyze → resolve dependencies → build → inspect report. Add a second game profile to demonstrate reuse.

The importer should offer analysis for an unknown input and explain what is missing. Automatic conversion applies to validated profiles and supported instruction/data formats; recognizing an ancestor or header alone should not mark a new game as supported.

## 10. Use GPT to orchestrate scripts and resolve concrete gaps

Give GPT the guide, the exact donor and source archives, the profile, the target and a short `RESUME.md`. Use scripts for repeated disassembly, code generation, hashing, asset conversion and comparisons. Use GPT to interpret evidence, develop missing adapters, review source/target semantics and choose the next bounded check.

Efficient operating rules:

- Search with `rg` and read targeted ranges. Return counts and exception lists rather than entire generated code banks or decoded binaries.
- Decode once and cache by source hash. Generate code deterministically; compile changed units after comparing complete dependency signatures.
- Include emitters, profile, headers, compiler version, flags, runtime adapters and service bindings in cache signatures. The old build caches are examples, not proof of complete dependency coverage.
- Parallelize independent read-only analysis or compile units only where workspace ownership is clear; serialize profile edits, linking and packaging.
- Use known matched helper routines to reduce implementation work. Prove the match before replacing a call.
- Avoid repeatedly asking GPT to translate long assembly dumps by prose. Have the lifter produce machine-readable blocks and unresolved sites.
- Preserve code and data separately. Do not convert all aligned words into pointers or byte-swap complete files indiscriminately.
- Run the checks that resolve the current gap; rerun relevant regression checks after changes. Broad random testing does not replace targeted flag, dispatch, layout and resource checks.
- Do not package every intermediate attempt. Package a defined milestone with its hashes, evidence, limits and continuation notes.

### Copy-and-paste GPT task instruction

```text
Use CPS2_MIPS_to_68000_GPT_Workflow.md as the working reference.

Donor: [exact archive/module and its expected identity]
Source checkpoint: [exact retained source archive]
Game profile: [profile file; identify anything still provisional]
Target: [stock CPS2 / named expanded FBNeo driver]
Engine scope: [native arcade backport / full Anthology reconstruction]
Requested milestone: [a concrete runnable path or complete specified build]

Start by verifying inputs and reproducing the recorded baseline. Reuse existing
translation, bindings, asset and validation tools wherever their assumptions
match the evidence. Put new game-specific addresses and layouts in the profile.

Recover complete dependencies for the milestone. Preserve widths, delay slots,
flags, pointer lifetimes and typed byte order. Keep unsupported instructions,
unresolved calls and unknown resource owners explicit; do not generate dummy
behavior to make linking succeed.

Keep source-versus-target behavior checks separate from target ROM/memory,
graphics, audio and timing checks. Report exactly what each check establishes.
Continue independent work when one dependency is blocked, and identify the
specific blocker. Do not call a draft, a successful compile or a clean ZIP a
finished playable conversion.

At the checkpoint, save generated sources, profile, build commands, exact
input/output hashes, validation evidence, unresolved work and RESUME.md.
```

### Minimal continuation record

| Field in `RESUME.md` | What GPT needs |
|---|---|
| Objective and target | Exact milestone, engine scope and board/driver. |
| Inputs | Archive names, persistent locations and source hashes. |
| Baseline and current candidate | Rebuild command and hashes; whether the current code is linked and runnable. |
| Verified work | Specific routine/feature, evidence file and matching source/output identity. |
| Remaining work | Unresolved instruction, helper, resource or allocation with its relevant address/reference. |
| Next action | One concrete step that resolves the next dependency. |

## 11. Validation and packaging

Use layered evidence with explicit scope:

| Check | What it establishes |
|---|---|
| Source hashes and rebuild equality | Correct input identity and repeatable output. |
| Isolated execution comparisons | Correct tested routine semantics, mapped memory writes and flags. |
| Dispatch and actor-layout checks | Correct tested entry, argument, pointer and field bindings. |
| Pixel/palette/composition round trips | Exact converted representation for the tested resource set. |
| Link, allocation and reference audits | Correct checked addresses, reservations and dependency references. |
| Emulator boot and gameplay runs | The specifically exercised game paths in that emulator revision. |
| Real target timing and hardware tests | The measured hardware behavior, distinct from host processing speed. |

When layouts legitimately differ, compare normalized game state and mapped fields; whole raw-RAM equality is appropriate only when the layouts match. Include edge cases for signed overflow, carry/borrow, partial writes, indirect targets, player sides, costume palettes and sound events. Full claims require coverage of the requested roster, moves, scenes, game flow and endings.

The bundled archive auditor performs the first byte/inventory checks:

```sh
python3 scripts/rom_audit.py path/to/rom.zip --output rom_inventory.json
python3 scripts/rom_audit.py path/to/rom.zip --manifest target_chip_manifest.json --output rom_inventory.json
```

Its optional manifest has this schema. This is a **synthetic format example**, not an actual CPS2 chip definition:

```json
{
  "schema_version": 1,
  "exact_member_set": true,
  "chip_byte_budgets": {"maincpu": 4},
  "members": [
    {"name": "example.bin", "size_bytes": 4, "region": "maincpu"}
  ]
}
```

Add expected `sha256` or `crc32` per member when exact bytes are required. If auditing a modified ROM, use its approved output hashes; retail hashes are expected to differ after a patch. Budget totals are sums of declared physical chip bytes, not an implementation of ROM load offsets, interleaving, mirrors or banks. Supply those checks through the actual target profile and driver.

Deliver the source/profile and a clear report with ROM ZIP members, fingerprints, target requirements, checks, limits and resume instructions. Preserve the matching emulator source/revision if a custom driver is required.

## 12. Included tools and scope

| Included file | Status |
|---|---|
| `scripts/generate_register_map.py` | Working profile-to-Markdown generator with optional donor identity check. |
| `profiles/upper_register_reference.json` | Transcribed Upper source reference; not a complete generic importer profile. |
| `scripts/float_to_fixed.py` | Working constant converter with exact scaling, explicit rounding, overflow handling and big-endian output. |
| `scripts/rom_audit.py` | Working ZIP/member integrity, digest, expected-member and declared chip-byte budget auditor. |
| `examples/upper_register_mapping.md` | Generated reference sheet from the included profile. |
| `examples/constant_conversion.json` | Generated example for signed 32-bit values with 16 fractional bits. |
| `validation/test_helpers.py`, `validation/HELPER_VALIDATION.md` | Reproducible helper checks and their recorded scope. |

The kit contains no commercial game binaries and no new full-game translator, GUI, engine adaptor or runnable ROM. The helpers reduce repeated work in GPT; the existing project translators remain in their named source archives.

## References and provenance

**Inspected project sources:**

- `SFA3_Upper_CPS2_Source_Checkpoint_09.zip`: stored register map; symbolic/native drafts; Guile field corrections, native bindings, data/audio builders and dispatch audit.
- `SFA3_Upper_QSound_Source_09_Checkpoint.zip`: AOT emitters, full-module/source hash checks, shared closure, SoftFloat build/link path, Windows host path and validation scope.
- `SFA3_Upper_Anthology_Native_Rebuild_04_Source.zip`: supplementary reference for the translation path. The guide does not claim a new full ROM audit or fresh playthrough of these archives.

**Primary technical documentation:**

1. [Ghidra P-code reference](https://ghidra.re/ghidra_docs/languages/html/pcoderef.html) and [SLEIGH reference](https://ghidra.re/ghidra_docs/languages/html/sleigh.html). P-code provides a common register-transfer representation; selecting it does not automatically supply a correct R5900-to-CPS2 implementation.
2. [Berkeley SoftFloat](https://www.jhauser.us/arithmetic/SoftFloat.html). Portable C software floating-point arithmetic; the project's source-specific wrapper and target integration remain necessary.
3. [MAME CPS2 driver source](https://github.com/mamedev/mame/blob/master/src/mame/capcom/cps2.cpp). Pin the exact target revision when using its ROM/load and device definitions; a current upstream URL is not a reproducible project identity.
