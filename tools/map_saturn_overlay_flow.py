#!/usr/bin/env python3
"""Apply the existing bounded-function analysis to verified resident overlays.

This is offline source analysis. Address literals are candidate roots, never
fabricated execution traces; the runtime remains exact static PC/word dispatch.
"""
import collections
import hashlib
import json
import lzma
from pathlib import Path
import struct
import subprocess
from emit_saturn_trace_aot import op_names

ROOT=Path(__file__).resolve().parents[1]
def sha(path):return hashlib.sha256(path.read_bytes()).hexdigest()

def main():
    manifest=ROOT/'reference/saturn_static_modules.json'
    windows_path=ROOT/'cache/oracle/saturn/zero3_windows.bin';windows=windows_path.read_bytes()
    if not windows.startswith(b'SWIN0001') or (len(windows)-8)%84:raise ValueError('Invalid original window evidence')
    baseline=set()
    for line in (ROOT/'cache/saturn/zero3/compiled_ir.jsonl').open():
        row=json.loads(line);baseline.add((row['pc']&0x07ffffff,row['raw']))
    known={pc for pc,word in baseline};names=op_names();reports=[];candidates={}
    for spec in json.loads(manifest.read_text())['modules']:
        source=ROOT/spec['source_file'];image=source.read_bytes();base=spec['load_base'];prefix=spec['verified_code_prefix_bytes']
        ranges=spec.get('verified_code_ranges',[[0,prefix]])
        proof=ROOT/spec['residency_file']
        if sha(source)!=spec['source_image_sha256'] or sha(proof)!=spec['residency_sha256']:raise ValueError('Overlay input changed')
        resident=lzma.decompress(proof.read_bytes());offset=base-0x06000000
        if not 0<prefix<=len(image):raise ValueError('Invalid resident code bound')
        previous=0
        for start,end in ranges:
            if start&1 or end&1 or not previous<=start<end<=prefix or resident[offset+start:offset+end]!=image[start:end]:raise ValueError('Resident code range differs')
            previous=end
        def verified(i,size=2):return any(start<=i and i+size<=end for start,end in ranges)
        actual=set()
        for at in range(8,len(windows),84):
            core,pc,word,block,mismatch=struct.unpack_from('<5I',windows,at);pc&=0x07ffffff
            if not mismatch and verified(pc-base) and verified(block-base,64) and windows[at+20:at+84]==image[block-base:block-base+64]:actual.add(pc-base)
        records=''.join(f'0 {base+i:08x} {int.from_bytes(image[i:i+2],"big"):04x} 0\n' for i in range(0,prefix-1,2))
        result=subprocess.run(['/tmp/alpha-saturn-reference/trace-ir'],input=records,capture_output=True,text=True,check=True)
        decoded={r['pc']-base:r for r in map(json.loads,result.stdout.splitlines())}
        def decode(i):
            row=decoded.get(i);return row if verified(i) and row and row['valid'] else None
        actual={i for i in actual if not(decode(i-2) and decode(i-2)['flags']&4)}
        boundaries=set()
        for r in spec['boundary_roots']:
            i=r['pc']-base
            if r['execution_observed'] or not decode(i) or decode(i)['raw']!=r['word']:raise ValueError('Invalid source boundary root')
            boundaries.add(i)
        mandatory=actual|boundaries
        literals={v-base for v, in struct.iter_unpack('>I',image[:len(image)//4*4]) if base<=v<base+prefix and not v&1}
        edges={};reverse=collections.defaultdict(set);bad=set();terminals=set();slots={};external=set();todo=collections.deque(mandatory|literals)
        while todo:
            i=todo.popleft()
            if i in edges:continue
            edges[i]=[];row=decode(i)
            if row is None:bad.add(i);continue
            flags=row['flags'];op=names[row['op']]
            if flags&4:
                delay=decode(i+2)
                if delay is None or delay['flags']&1 or (delay['flags']&8192 and names[delay['op']] not in {'SH2_OP_MOVA','SH2_OP_MOVW_PC','SH2_OP_MOVL_PC'}):bad.add(i);continue
                slots[i]=i+2
            successors=[]
            if not flags&1 or op=='SH2_OP_TRAPA':successors=[i+2]
            elif flags&2:successors=[(row['target']&0x07ffffff)-base,i+(4 if flags&4 else 2)]
            elif op=='SH2_OP_BRA':successors=[(row['target']&0x07ffffff)-base]
            elif flags&8:
                successors=[i+(4 if flags&4 else 2)]
                if op=='SH2_OP_BSR':successors.append((row['target']&0x07ffffff)-base)
            else:terminals.add(i)
            for successor in successors:
                if not 0<=successor<prefix and base+successor in known:
                    external.add(base+successor)
                    if op=='SH2_OP_BRA':terminals.add(i)
                    continue
                edges[i].append(successor);reverse[successor].add(i);todo.append(successor)
        def ancestors(seeds):
            reached=set(seeds);todo=collections.deque(seeds)
            while todo:
                for prev in reverse[todo.popleft()]-reached:reached.add(prev);todo.append(prev)
            return reached
        invalid=ancestors(bad);returning=ancestors(terminals)
        if mandatory&invalid:raise ValueError('Verified overlay root reaches an invalid/outside path')
        accepted={r for r in literals if r in returning and r not in invalid}
        kept=set();todo=collections.deque(mandatory|accepted)
        while todo:
            i=todo.popleft()
            if i in kept:continue
            kept.add(i);todo.extend(edges[i])
        instructions=kept|{slots[i] for i in kept if i in slots}
        for i in sorted(instructions):
            row=dict(decode(i));row.update(source_file=spec['source_file'],source_image_sha256=spec['source_image_sha256'],load_base=base,verified_code_prefix_bytes=prefix,execution_observed=False,provenance_class='Static bounded function in exact resident overlay')
            candidates.setdefault((row['pc'],row['raw']),row)
        reports.append(dict(source_file=spec['source_file'],load_base=base,verified_prefix_bytes=prefix,verified_code_ranges=ranges,actual_window_roots=len(actual),native_boundary_roots=len(boundaries),candidate_literal_roots=len(literals),accepted_literal_roots=len(accepted),candidate_versions=len(instructions),cross_module_direct_targets=sorted(external)))
    target=ROOT/'cache/saturn/zero3/overlay_ir.jsonl'
    with target.open('w') as out:
        for row in candidates.values():out.write(json.dumps(row,separators=(',',':'))+'\n')
    report=dict(source_manifest_sha256=sha(manifest),original_windows_sha256=sha(windows_path),candidate_ir_sha256=sha(target),candidate_versions=len(candidates),additional_versions=len(set(candidates)-baseline),modules=reports,actual_fetch_records_added=0,execution_coverage_claimed=False,runtime_code_generation=False)
    (ROOT/'evidence/saturn_overlay_flow.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
if __name__=='__main__':main()
