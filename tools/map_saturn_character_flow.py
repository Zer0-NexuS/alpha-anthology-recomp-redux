#!/usr/bin/env python3
"""Recover bounded static character-code candidates from linked source images.

No instruction executes here. Source address constants are potential function
roots, not evidence that those functions executed. Invalid/data paths are
rejected; actual original fetch records are never fabricated or replaced.
"""
import collections
import hashlib
import json
from pathlib import Path
import re
import struct
import subprocess
import time

ROOT = Path(__file__).resolve().parents[1]
BASE = 0x00200000
STRIDE = 0x16c00
OUT = Path('/tmp/alpha-saturn-character-flow')


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def signature(row, names, hooked):
    pc = row['pc'] & 0x07ffffff
    relative = names[row['op']] in {
        'SH2_OP_MOVW_PC', 'SH2_OP_MOVL_PC', 'SH2_OP_MOVA',
        'SH2_OP_BRA', 'SH2_OP_BSR', 'SH2_OP_BT', 'SH2_OP_BF',
        'SH2_OP_BTS', 'SH2_OP_BFS'}
    return (*[row[k] for k in ['raw', 'op', 'flags', 'n', 'm', 'size', 'imm', 'disp']],
            ((row['target'] - row['pc']) & 0xffffffff) if relative else None,
            pc if (pc, row['raw']) in hooked else None)


def main():
    started = time.monotonic()
    OUT.mkdir(exist_ok=True)
    source = ROOT / 'third_party/SaturnRecomp/external/sh2-recomp-core/common'
    executable = OUT / 'decode'
    subprocess.run(['cc', '-std=gnu11', '-O2', '-I' + str(source),
                    str(ROOT / 'tools/saturn_trace_ir.c'), str(source / 'sh2_decoder.c'),
                    '-o', str(executable)], check=True)
    enum = (source / 'sh2_isa.h').read_text()
    names = re.findall(r'\bSH2_OP_\w+\b', enum[enum.index('typedef enum {'):enum.index('} sh2_op;')])
    manifest = json.loads((ROOT / 'evidence/saturn_character_slots.json').read_text())
    if not manifest['all_slot_variants_only_shift_pointers']:
        raise SystemExit('Verify the linked player-slot variants first')
    families = []
    contexts = collections.defaultdict(set)
    words = set()
    for entry in manifest['families']:
        images = []
        for record in entry['source_files']:
            path = ROOT / record['path']
            if sha(path) != record['sha256']:
                raise SystemExit('Original character source changed: ' + str(path))
            images.append(path.read_bytes())
        if len({len(image) for image in images}) != 1 or len(images[0]) > STRIDE:
            raise SystemExit('Invalid player-slot image size')
        unchanged = {offset for offset in range(0, len(images[0]) - 1, 2)
                     if images[0][offset:offset + 2] == images[1][offset:offset + 2] == images[2][offset:offset + 2]}
        index = len(families)
        for slot, image in enumerate(images):
            for offset in range(0, len(image) - 63, 64):
                contexts[(slot, offset, image[offset:offset + 64])].add(index)
        for offset in unchanged:
            words.add((offset & 2, int.from_bytes(images[0][offset:offset + 2], 'big')))
        families.append(dict(entry=entry, images=images, unchanged=unchanged, actual_roots=set()))
    windows_path = ROOT / 'cache/oracle/saturn/zero3_windows.bin'
    windows = windows_path.read_bytes()
    if not windows.startswith(b'SWIN0001') or (len(windows) - 8) % 84:
        raise SystemExit('Invalid original resident-window evidence')
    for at in range(8, len(windows), 84):
        core, pc, word, block, mismatch = struct.unpack_from('<5I', windows, at)
        pc &= 0x07ffffff
        if mismatch or not BASE <= pc < BASE + 3 * STRIDE:
            continue
        slot = (pc - BASE) // STRIDE
        origin = BASE + slot * STRIDE
        for index in contexts.get((slot, block - origin, windows[at + 20:at + 84]), ()):
            offset = pc - origin
            if offset in families[index]['unchanged']:
                families[index]['actual_roots'].add(offset)
    records = ''.join(f'0 {BASE + align:08x} {word:04x} 0\n' for align, word in sorted(words))
    result = subprocess.run([str(executable)], input=records, capture_output=True, text=True, check=True)
    templates = {}
    for line in result.stdout.splitlines():
        row = json.loads(line)
        templates[(row['pc'] & 2, row['raw'])] = row
    del result, records, contexts, windows
    baseline_path = ROOT / 'cache/saturn/zero3/compiled_ir.jsonl'
    baseline_keys = set()
    baseline_signatures = set()
    hooked = set()
    for name, key in [('saturn_viewport_culling.json', 'sites'),
                      ('saturn_player_bounds.json', 'sites'), ('saturn_meter_layout.json', 'sites'),
                      ('saturn_loading.json', 'screen_sites')]:
        for row in json.loads((ROOT / 'reference' / name).read_text())[key]:
            hooked.add((row['pc'], row['word']))
    for line in baseline_path.read_text().splitlines():
        row = json.loads(line)
        baseline_keys.add((row['pc'] & 0x07ffffff, row['raw']))
        baseline_signatures.add(signature(row, names, hooked))
    seen = set()
    new_signatures = set()
    reports = []
    target = ROOT / 'cache/saturn/zero3/character_ir.jsonl'
    pending = target.with_suffix('.pending')
    with pending.open('w') as output:
        for family in families:
            entry, images = family['entry'], family['images']
            image, unchanged = images[0], family['unchanged']
            decoded = {}

            def decode(offset):
                if offset not in decoded:
                    if offset not in unchanged:
                        decoded[offset] = None
                    else:
                        word = int.from_bytes(image[offset:offset + 2], 'big')
                        template = templates[(offset & 2, word)]
                        row = dict(template)
                        row['pc'] = BASE + offset
                        if row['target']:
                            row['target'] = (row['pc'] + template['target'] - template['pc']) & 0xffffffff
                        decoded[offset] = row if row['valid'] else None
                return decoded[offset]

            literal_roots = {value - BASE for (value,) in struct.iter_unpack('>I', image[:len(image) // 4 * 4])
                             if BASE <= value < BASE + len(image) - 1 and not value & 1}
            actual = {offset for offset in family['actual_roots']
                      if not (decode(offset - 2) and decode(offset - 2)['flags'] & 4)}
            mandatory = {0} | actual
            all_roots = mandatory | literal_roots
            todo = collections.deque(all_roots)
            edges = {}
            reverse = collections.defaultdict(set)
            bad, terminals, slots = set(), set(), {}
            while todo:
                offset = todo.popleft()
                if offset in edges:
                    continue
                row = decode(offset)
                edges[offset] = []
                if row is None:
                    bad.add(offset)
                    continue
                flags, op = row['flags'], names[row['op']]
                if flags & 4:
                    delay = decode(offset + 2)
                    if (delay is None or delay['flags'] & 1 or
                            (delay['flags'] & 8192 and names[delay['op']] not in
                             {'SH2_OP_MOVA', 'SH2_OP_MOVW_PC', 'SH2_OP_MOVL_PC'})):
                        bad.add(offset)
                        continue
                    slots[offset] = offset + 2
                successors = []
                if not flags & 1 or op == 'SH2_OP_TRAPA':
                    successors = [offset + 2]
                elif flags & 2:
                    successors = [row['target'] - BASE, offset + (4 if flags & 4 else 2)]
                elif op == 'SH2_OP_BRA':
                    successors = [row['target'] - BASE]
                elif flags & 8:
                    successors = [offset + (4 if flags & 4 else 2)]
                    if op == 'SH2_OP_BSR':
                        successors.append(row['target'] - BASE)
                else:
                    terminals.add(offset)
                edges[offset] = successors
                for successor in successors:
                    reverse[successor].add(offset)
                    todo.append(successor)

            def ancestors(seeds):
                reached = set(seeds)
                queue = collections.deque(seeds)
                while queue:
                    for predecessor in reverse[queue.popleft()] - reached:
                        reached.add(predecessor)
                        queue.append(predecessor)
                return reached

            bad_reachable, returning = ancestors(bad), ancestors(terminals)
            accepted = {root for root in literal_roots if root in returning and root not in bad_reachable}
            roots = mandatory | accepted
            kept, todo = set(), collections.deque(roots)
            while todo:
                offset = todo.popleft()
                if offset in kept or offset in bad:
                    continue
                kept.add(offset)
                todo.extend(edges[offset])
            instructions = kept | {slots[offset] for offset in kept if offset in slots}
            for slot in range(3):
                origin = BASE + slot * STRIDE
                for offset in sorted(instructions):
                    row = dict(decode(offset))
                    row['pc'] = origin + offset
                    if row['target']:
                        row['target'] = (row['target'] + slot * STRIDE) & 0xffffffff
                    key = row['pc'], row['raw']
                    if key in seen:
                        continue
                    seen.add(key)
                    row.update(physical_pc=row['pc'], source_image_sha256=entry['source_files'][slot]['sha256'],
                               source_file=entry['source_files'][slot]['path'], execution_observed=False,
                               provenance_class='Static bounded function candidate in a linked original character image')
                    output.write(json.dumps(row, separators=(',', ':')) + '\n')
                    sig = signature(row, names, hooked)
                    if sig not in baseline_signatures:
                        new_signatures.add(sig)
            reports.append(dict(character_id=entry['character_id'], image_bytes=len(image),
                                matching_actual_context_roots=len(actual), literal_address_candidates=len(literal_roots),
                                accepted_literal_roots=len(accepted), rejected_literal_roots=len(literal_roots - accepted),
                                retained_instruction_offsets=len(instructions), rejected_graph_nodes=len(bad),
                                mandatory_roots_with_rejected_paths=len(mandatory & bad_reachable)))
            print(f"Character graphs {len(reports)}/{len(families)}: {len(instructions)} instruction offsets", flush=True)
    pending.replace(target)
    report = dict(source_slot_manifest_sha256=sha(ROOT / 'evidence/saturn_character_slots.json'),
                  original_window_sha256=sha(windows_path), observed_ir_sha256=sha(ROOT / 'cache/saturn/zero3/observed_ir.jsonl'),
                  candidate_ir=str(target.relative_to(ROOT)), candidate_ir_sha256=sha(target),
                  source_families=reports, candidate_pc_versions=len(seen), new_pc_versions=len(seen - baseline_keys),
                  total_union_pc_versions=len(seen | baseline_keys), new_semantic_body_signatures=len(new_signatures),
                  existing_semantic_body_signatures=len(baseline_signatures), source_address_candidates_are_not_observed_calls=True,
                  actual_fetch_records_added=0, runtime_cpu_decode=False, runtime_code_generation=False,
                  execution_coverage_claimed=False, applied_to_native_build=False,
                  elapsed_seconds=time.monotonic() - started)
    (ROOT / 'evidence/saturn_character_flow.json').write_text(json.dumps(report, indent=2) + '\n')
    print(json.dumps({k: v for k, v in report.items() if k != 'source_families'}, indent=2), flush=True)


if __name__ == '__main__':
    main()
