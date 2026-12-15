#!/usr/bin/env python3
"""Recover bounded functions in the exact resident common combat-code image."""
import collections
import hashlib
import json
from pathlib import Path
import struct
import subprocess
import tarfile
from emit_saturn_trace_aot import op_names,body_signature

ROOT=Path(__file__).resolve().parents[1]
BASE=0x06087800


def sha(path):return hashlib.sha256(path.read_bytes()).hexdigest()


def main():
    source=ROOT/'cache/saturn/zero3/PLAYER.Z';image=source.read_bytes();image_digest=sha(source)
    if image_digest!='4876e9250f5f134c9ef5562559e9ebbe9dcd9aa63f8ffc8533b675f718ef1e11':
        raise ValueError('Common original combat image changed')
    # Two independently captured live matches contain this entire immutable
    # prefix. The following bytes are mutable tables/work, not assumed code.
    captures=[Path('/tmp/alpha-saturn-roster/oracle-wide-21-dhalsim.high.bin'),
              Path('/tmp/alpha-saturn-roster/wall-native-chunli-corner.high.bin')]
    prefix=0x1d1c0;proof=[]
    for path in captures:
        if path.exists():memory=path.read_bytes()
        else:
            with tarfile.open(ROOT/'cache/oracle/saturn/wide_character_reference_trials.tar.xz','r:xz') as archive:
                memory=archive.extractfile('residency/'+path.name).read()
        resident=memory[BASE-0x06000000:BASE-0x06000000+len(image)]
        if resident[:prefix]!=image[:prefix]:raise ValueError('Resident common combat code differs from source')
        proof.append(dict(capture=path.name,capture_sha256=hashlib.sha256(memory).hexdigest(),identical_prefix_bytes=prefix,
                          identical_prefix_sha256=hashlib.sha256(resident[:prefix]).hexdigest(),
                          later_mutable_differences=sum(a!=b for a,b in zip(resident[prefix:],image[prefix:]))))
    windows_path=ROOT/'cache/oracle/saturn/zero3_windows.bin';windows=windows_path.read_bytes()
    if not windows.startswith(b'SWIN0001') or (len(windows)-8)%84:raise ValueError('Invalid actual fetch-window evidence')
    actual=set()
    for at in range(8,len(windows),84):
        core,pc,word,block,mismatch=struct.unpack_from('<5I',windows,at);pc&=0x07ffffff
        if (not mismatch and BASE<=pc<BASE+prefix and BASE<=block and block+64<=BASE+prefix and
                windows[at+20:at+84]==image[block-BASE:block-BASE+64] and
                int.from_bytes(image[pc-BASE:pc-BASE+2],'big')==word):actual.add(pc-BASE)
    records=''.join(f'0 {BASE+offset:08x} {int.from_bytes(image[offset:offset+2],"big"):04x} 0\n'
                    for offset in range(0,prefix,2))
    run=subprocess.run(['/tmp/alpha-saturn-reference/trace-ir'],input=records,capture_output=True,text=True,check=True)
    decoded={row['pc']-BASE:row for row in map(json.loads,run.stdout.splitlines())};names=op_names()
    baseline=set();signatures=set()
    for line in (ROOT/'cache/saturn/zero3/compiled_ir.jsonl').open():
        row=json.loads(line);baseline.add((row['pc']&0x07ffffff,row['raw']))
        signatures.add(body_signature(row,names))
    known_addresses={key[0] for key in baseline}
    def decode(offset):
        row=decoded.get(offset)
        return row if row and row['valid'] else None
    actual={offset for offset in actual if not (decode(offset-2) and decode(offset-2)['flags']&4)}
    literals={value-BASE for (value,) in struct.iter_unpack('>I',image[:len(image)//4*4])
              if BASE<=value<BASE+prefix and not value&1}
    mandatory=actual|{0};todo=collections.deque(mandatory|literals)
    edges={};reverse=collections.defaultdict(set);bad=set();terminals=set();slots={};external=set()
    while todo:
        offset=todo.popleft()
        if offset in edges:continue
        edges[offset]=[];row=decode(offset)
        if row is None:bad.add(offset);continue
        flags=row['flags'];op=names[row['op']]
        if flags&4:
            delay=decode(offset+2)
            if (delay is None or delay['flags']&1 or (delay['flags']&8192 and
                    names[delay['op']] not in {'SH2_OP_MOVA','SH2_OP_MOVW_PC','SH2_OP_MOVL_PC'})):
                bad.add(offset);continue
            slots[offset]=offset+2
        successors=[]
        if not flags&1 or op=='SH2_OP_TRAPA':successors=[offset+2]
        elif flags&2:successors=[(row['target']&0x07ffffff)-BASE,offset+(4 if flags&4 else 2)]
        elif op=='SH2_OP_BRA':successors=[(row['target']&0x07ffffff)-BASE]
        elif flags&8:
            successors=[offset+(4 if flags&4 else 2)]
            if op=='SH2_OP_BSR':successors.append((row['target']&0x07ffffff)-BASE)
        else:terminals.add(offset)
        for successor in successors:
            if not 0<=successor<prefix and BASE+successor in known_addresses:
                external.add(BASE+successor)
                if op=='SH2_OP_BRA':terminals.add(offset)
                continue
            edges[offset].append(successor);reverse[successor].add(offset);todo.append(successor)
    def ancestors(seeds):
        reached=set(seeds);queue=collections.deque(seeds)
        while queue:
            for previous in reverse[queue.popleft()]-reached:reached.add(previous);queue.append(previous)
        return reached
    invalid=ancestors(bad);returning=ancestors(terminals)
    if mandatory&invalid:raise ValueError('An actual common-code root reaches an invalid/unmapped static path')
    accepted={root for root in literals if root in returning and root not in invalid}
    kept=set();todo=collections.deque(mandatory|accepted)
    while todo:
        offset=todo.popleft()
        if offset in kept:continue
        kept.add(offset);todo.extend(edges[offset])
    instructions=kept|{slots[offset] for offset in kept if offset in slots}
    target=ROOT/'cache/saturn/zero3/common_player_ir.jsonl';keys=set();new_bodies=set()
    with target.open('w') as output:
        for offset in sorted(instructions):
            row=dict(decode(offset));key=row['pc'],row['raw'];keys.add(key)
            row.update(source_file=str(source.relative_to(ROOT)),source_image_sha256=image_digest,
                       load_base=BASE,verified_code_prefix_bytes=prefix,execution_observed=False,
                       provenance_class='Static bounded function in exact resident common combat code')
            output.write(json.dumps(row,separators=(',',':'))+'\n')
            sig=body_signature(row,names)
            if sig not in signatures:new_bodies.add(sig)
    report=dict(source_file=str(source.relative_to(ROOT)),source_image_sha256=sha(source),load_base=BASE,
                verified_prefix_bytes=prefix,resident_prefix_proofs=proof,original_windows_sha256=sha(windows_path),
                observed_ir_sha256=sha(ROOT/'cache/saturn/zero3/observed_ir.jsonl'),
                candidate_ir_sha256=sha(target),candidate_versions=len(keys),additional_versions=len(keys-baseline),
                additional_body_signatures=len(new_bodies),actual_context_roots=len(actual),
                potential_source_address_roots=len(literals),accepted_source_address_roots=len(accepted),
                cross_module_direct_targets=[f'{pc:08x}' for pc in sorted(external)],
                original_missing_site_included=(0x06094488,0xe702) in keys,
                source_address_roots_are_candidates_not_observed_calls=True,actual_fetch_records_added=0,
                execution_coverage_claimed=False,runtime_cpu_decode=False,runtime_code_generation=False)
    (ROOT/'evidence/saturn_common_player_flow.json').write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps({k:v for k,v in report.items() if k!='cross_module_direct_targets'},indent=2))


if __name__=='__main__':main()
