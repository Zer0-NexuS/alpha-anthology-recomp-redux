#!/usr/bin/env python3
"""Compile direct control-flow closure from original code, without table guesses.

Actual-fetch records remain separate. Additional entries come only from the
exact first-read image and deterministic fallthrough/direct-branch edges from
actual observed entries. Computed jump targets are not guessed. Runtime still
requires an exact precompiled PC/opcode match and never decodes guest code.
"""
import collections
import hashlib
import json
from pathlib import Path
import re
import subprocess
import struct

ROOT=Path(__file__).resolve().parents[1]
def sha(path):
    digest=hashlib.sha256()
    with path.open('rb') as source:
        for block in iter(lambda:source.read(1024*1024),b''):digest.update(block)
    return digest.hexdigest()


def add_character_candidates(folder,rows,observed_digest,windows_digest):
    report_path=ROOT/'evidence/saturn_character_flow.json'
    if not report_path.exists():return None
    report=json.loads(report_path.read_text());slots_path=ROOT/'evidence/saturn_character_slots.json'
    candidate=folder/'character_ir.jsonl'
    if (report['observed_ir_sha256']!=observed_digest or report['original_window_sha256']!=windows_digest or
            report['source_slot_manifest_sha256']!=sha(slots_path) or report['candidate_ir_sha256']!=sha(candidate)):
        raise ValueError('Regenerate static character candidates after changing the original evidence')
    sources={}
    for family in json.loads(slots_path.read_text())['families']:
        for record in family['source_files']:
            path=ROOT/record['path']
            if sha(path)!=record['sha256']:raise ValueError('Original linked character source changed')
            sources[record['path']]=(path.read_bytes(),0x00200000+record['slot']*0x16c00,record['sha256'])
    before=len(rows);count=0
    with candidate.open() as source:
        for line in source:
            row=json.loads(line);count+=1
            image,base,image_digest=sources[row['source_file']]
            pc=row['pc'];offset=pc-base
            if (not row['valid'] or row.get('execution_observed') is not False or
                    not str(row['provenance_class']).startswith('Static ') or
                    row['source_image_sha256']!=image_digest or offset&1 or not 0<=offset<len(image)-1 or
                    row['raw']!=int.from_bytes(image[offset:offset+2],'big')):
                raise ValueError('Static character candidate does not match its exact source image')
            key=(pc,row['raw'])
            if key in rows:
                for field in ('op','flags','n','m','size','imm','disp','target'):
                    original=rows[key][field];value=row[field]
                    if field=='target':original&=0x07ffffff;value&=0x07ffffff
                    if original!=value:
                        raise ValueError(f'Character candidate disagrees at {pc:08x}/{row["raw"]:04x} {field}: {rows[key][field]} versus {row[field]}')
            else:rows[key]=row
    if count!=report['candidate_pc_versions']:raise ValueError('Static character candidate count changed')
    return dict(candidate_versions=count,additional_versions=len(rows)-before,source_files=len(sources),
                candidate_ir_sha256=report['candidate_ir_sha256'],analysis_sha256=sha(report_path),
                source_address_roots_are_candidates_not_observed_calls=True,execution_coverage_claimed=False)


def add_common_candidates(folder,rows,observed_digest,windows_digest):
    report_path=ROOT/'evidence/saturn_common_player_flow.json'
    if not report_path.exists():return None
    report=json.loads(report_path.read_text());candidate=folder/'common_player_ir.jsonl'
    image=(ROOT/report['source_file']).read_bytes();base=report['load_base'];prefix=report['verified_prefix_bytes']
    if (report['observed_ir_sha256']!=observed_digest or report['original_windows_sha256']!=windows_digest or
            report['source_image_sha256']!=hashlib.sha256(image).hexdigest() or report['candidate_ir_sha256']!=sha(candidate)):
        raise ValueError('Regenerate common combat candidates after changing original evidence')
    if any(proof['identical_prefix_bytes']!=prefix or proof['identical_prefix_sha256']!=hashlib.sha256(image[:prefix]).hexdigest()
           for proof in report['resident_prefix_proofs']):raise ValueError('Resident code-prefix proof changed')
    before=len(rows);count=0
    with candidate.open() as source:
        for line in source:
            row=json.loads(line);count+=1;offset=row['pc']-base
            if (not row['valid'] or row.get('execution_observed') is not False or offset&1 or not 0<=offset<prefix-1 or
                    row['source_file']!=report['source_file'] or row['source_image_sha256']!=report['source_image_sha256'] or
                    row['raw']!=int.from_bytes(image[offset:offset+2],'big')):raise ValueError('Invalid exact common code candidate')
            key=(row['pc'],row['raw'])
            if key in rows:
                for field in ('op','flags','n','m','size','imm','disp','target'):
                    original=rows[key][field];value=row[field]
                    if field=='target':original&=0x07ffffff;value&=0x07ffffff
                    if original!=value:raise ValueError('Common candidate instruction semantics disagree')
            else:rows[key]=row
    if count!=report['candidate_versions']:raise ValueError('Common candidate count changed')
    return dict(candidate_versions=count,additional_versions=len(rows)-before,candidate_ir_sha256=report['candidate_ir_sha256'],
                analysis_sha256=sha(report_path),execution_coverage_claimed=False)


def add_overlay_candidates(folder,rows,windows_digest):
    report_path=ROOT/'evidence/saturn_overlay_flow.json'
    if not report_path.exists():return None
    manifest=ROOT/'reference/saturn_static_modules.json';report=json.loads(report_path.read_text())
    candidate=folder/'overlay_ir.jsonl'
    if report['source_manifest_sha256']!=sha(manifest) or report['original_windows_sha256']!=windows_digest or report['candidate_ir_sha256']!=sha(candidate):raise ValueError('Regenerate bounded overlay candidates')
    specs={s['source_file']:s for s in json.loads(manifest.read_text())['modules']};images={}
    for name,spec in specs.items():
        image=(ROOT/name).read_bytes()
        if hashlib.sha256(image).hexdigest()!=spec['source_image_sha256']:raise ValueError('Static overlay image changed')
        images[name]=image
    before=len(rows);count=0
    for line in candidate.open():
        row=json.loads(line);count+=1;spec=specs[row['source_file']];offset=row['pc']-spec['load_base'];image=images[row['source_file']]
        ranges=spec.get('verified_code_ranges',[[0,spec['verified_code_prefix_bytes']]])
        if not row['valid'] or row.get('execution_observed') is not False or row['source_image_sha256']!=spec['source_image_sha256'] or offset&1 or not any(start<=offset and offset+2<=end for start,end in ranges) or row['raw']!=int.from_bytes(image[offset:offset+2],'big'):raise ValueError('Invalid exact overlay candidate')
        key=row['pc'],row['raw']
        if key in rows:
            for field in ('op','flags','n','m','size','imm','disp','target'):
                left=rows[key][field];right=row[field]
                if field=='target':left&=0x07ffffff;right&=0x07ffffff
                if left!=right:raise ValueError('Overlay candidate semantics disagree')
        else:rows[key]=row
    if count!=report['candidate_versions']:raise ValueError('Overlay candidate count changed')
    return dict(candidate_versions=count,additional_versions=len(rows)-before,candidate_ir_sha256=report['candidate_ir_sha256'],analysis_sha256=sha(report_path),execution_coverage_claimed=False)


def main():
    folder=ROOT/'cache/saturn/zero3';image=(folder/'1STREAD.PRG').read_bytes();base=0x06008000
    digest=hashlib.sha256(image).hexdigest()
    if digest!='a209e65e40828903c502a082b778b658b4fe1794543c3ade3fe42e8d24e5286f':raise SystemExit('Different first-read program')
    observed_bytes=(folder/'observed_ir.jsonl').read_bytes()
    observed=[json.loads(line) for line in observed_bytes.splitlines()]
    rows={(row['pc']&0x07ffffff,row['raw']):row for row in observed}
    decoded={row['pc']&0x07ffffff:row for row in observed if base<=(row['pc']&0x07ffffff)<base+len(image)-1 and
        int.from_bytes(image[(row['pc']&0x07ffffff)-base:(row['pc']&0x07ffffff)-base+2],'big')==row['raw']}
    # A matching opcode alone is insufficient proof of the loaded module.
    # Require the complete actual 64-byte resident window to match the image.
    windows=(ROOT/'cache/oracle/saturn/zero3_windows.bin').read_bytes();proven=set()
    if not windows.startswith(b'SWIN0001') or (len(windows)-8)%84:raise SystemExit('Invalid actual window evidence')
    for at in range(8,len(windows),84):
        core,pc,word,block,mismatch=struct.unpack_from('<5I',windows,at);physical=pc&0x07ffffff
        if not mismatch and base<=block and block+64<=base+len(image) and windows[at+20:at+84]==image[block-base:block-base+64]:
            if physical in decoded and decoded[physical]['raw']==word:proven.add(physical)
    # Delay slots do not flow into the word after a return/jump. A direct
    # branch into the same address will add that normal entry independently.
    seeds={pc for pc in proven if pc-2 not in decoded or not decoded[pc-2]['flags']&4}
    observed_seeds=len(seeds)
    # A native coverage stop proves a dispatch boundary, not execution of the
    # missing instruction. Keep those roots separate from actual-fetch data.
    # Require an independently retained 64-byte resident window as well as the
    # exact source word before closing its original direct control flow.
    boundary_manifest=ROOT/'reference/saturn_static_boundaries.json'
    boundary_roots=[]
    if boundary_manifest.exists():
        import lzma
        spec=json.loads(boundary_manifest.read_text())
        if spec['source_image_sha256']!=digest or spec['load_base']!=base:
            raise ValueError('First-read boundary source identity changed')
        for boundary in spec['roots']:
            pc=boundary['pc'];offset=pc-base
            proof=ROOT/boundary['residency_file']
            if (boundary.get('execution_observed') is not False or pc&1 or
                    not 0<=offset<=len(image)-64 or
                    int.from_bytes(image[offset:offset+2],'big')!=boundary['word'] or
                    sha(proof)!=boundary['residency_sha256']):
                raise ValueError('Invalid first-read native boundary')
            resident=lzma.decompress(proof.read_bytes())
            at=pc-0x06000000
            if resident[at:at+64]!=image[offset:offset+64]:
                raise ValueError('First-read boundary resident window differs')
            boundary_roots.append(pc)
        seeds.update(boundary_roots)
    todo=set(seeds);visited=set();missing=set();invalid=set();extra=[];edges=collections.Counter()
    source=ROOT/'third_party/SaturnRecomp/external/sh2-recomp-core/common'
    executable=Path('/tmp/alpha-saturn-reference/trace-ir')
    if not executable.exists():subprocess.run(['cc','-std=gnu11','-O2','-I'+str(source),str(ROOT/'tools/saturn_trace_ir.c'),str(source/'sh2_decoder.c'),'-o',str(executable)],check=True)
    enum=(source/'sh2_isa.h').read_text();names=re.findall(r'\bSH2_OP_\w+\b',enum[enum.index('typedef enum {'):enum.index('} sh2_op;')])
    while todo:
        batch=sorted(todo-visited);todo.clear()
        need=[pc for pc in batch if pc not in decoded and base<=pc<base+len(image)-1 and not pc&1]
        if need:
            records=''.join(f'0 {pc:08x} {int.from_bytes(image[pc-base:pc-base+2],"big"):04x} 0\n' for pc in need)
            result=subprocess.run([str(executable)],input=records,capture_output=True,text=True,check=True)
            for line in result.stdout.splitlines():
                row=json.loads(line);pc=row['pc'];decoded[pc]=row
                if row['valid']:
                    row.update(physical_pc=pc,provenance_class='Static direct control flow from actual first-read entries',source_image_sha256=digest)
                    extra.append(row)
        for pc in batch:
            visited.add(pc)
            if not base<=pc<base+len(image)-1 or pc&1:missing.add(pc);continue
            row=decoded[pc]
            if not row['valid']:invalid.add(pc);continue
            flags=row['flags'];op=names[row['op']]
            if flags&4:
                # A fetched delay word is statically bound at pc+2. Its own
                # apparent linear edge is not an instruction after the branch.
                slot=pc+2
                if slot not in decoded:
                    word=int.from_bytes(image[slot-base:slot-base+2],'big') if base<=slot<base+len(image)-1 else None
                    if word is not None:
                        result=subprocess.run([str(executable)],input=f'0 {slot:08x} {word:04x} 0\n',capture_output=True,text=True,check=True)
                        entry=json.loads(result.stdout);decoded[slot]=entry
                        if entry['valid']:
                            entry.update(physical_pc=slot,provenance_class='Static branch delay slot in exact first-read image',source_image_sha256=digest);extra.append(entry)
                        else:invalid.add(slot)
                    else:missing.add(slot)
                edges['delay_slots']+=1
            next_pcs=[]
            if not flags&1:next_pcs=[pc+2];edges['fallthrough']+=1
            elif op=='SH2_OP_TRAPA':next_pcs=[pc+2];edges['trap_return_fallthrough']+=1
            elif flags&2:
                next_pcs=[row['target']&0x07ffffff,pc+(4 if flags&4 else 2)];edges['conditional']+=1
            elif op=='SH2_OP_BRA':next_pcs=[row['target']&0x07ffffff];edges['direct_jump']+=1
            elif flags&8:
                next_pcs=[pc+(4 if flags&4 else 2)]
                if op=='SH2_OP_BSR':next_pcs.append(row['target']&0x07ffffff);edges['direct_call']+=1
                else:edges['computed_call_return_only']+=1
            else:edges['return_or_computed_jump_stop']+=1
            todo.update(next_pc for next_pc in next_pcs if next_pc not in visited)
    # Observed versions are authoritative and retain their original provenance.
    for row in extra:rows.setdefault((row['pc'],row['raw']),row)
    first_read_additions=len(rows)-len({(r['pc']&0x07ffffff,r['raw']) for r in observed})
    characters=add_character_candidates(folder,rows,hashlib.sha256(observed_bytes).hexdigest(),hashlib.sha256(windows).hexdigest())
    common=add_common_candidates(folder,rows,hashlib.sha256(observed_bytes).hexdigest(),hashlib.sha256(windows).hexdigest())
    overlays=add_overlay_candidates(folder,rows,hashlib.sha256(windows).hexdigest())
    output=folder/'compiled_ir.jsonl'
    pending=output.with_suffix('.pending')
    with pending.open('w') as target:
        for row in rows.values():target.write(json.dumps(row,separators=(',',':'))+'\n')
    pending.replace(output)
    report=dict(source_image_sha256=digest,observed_ir_sha256=hashlib.sha256(observed_bytes).hexdigest(),actual_first_read_matching_contexts=len(proven),actual_first_read_seeds=observed_seeds,delay_slot_seeds_excluded=len(proven)-observed_seeds,source_verified_boundary_roots=[f'{pc:08x}' for pc in boundary_roots],boundary_manifest_sha256=sha(boundary_manifest) if boundary_manifest.exists() else None,additional_static_versions=len(rows)-len({(r['pc']&0x07ffffff,r['raw']) for r in observed}),
        first_read_static_additions=first_read_additions,character_candidates=characters,common_combat_candidates=common,overlay_candidates=overlays,
        total_physical_pc_versions=len(rows),compiled_ir_sha256=sha(output),edges=dict(edges),
        invalid_static_paths=[f'{pc:08x}' for pc in sorted(invalid)],outside_image_targets=[f'{pc:08x}' for pc in sorted(missing)],
        computed_jump_table_scanning=False,actual_fetches_fabricated=False,runtime_code_generation=False,
        all_game_coverage_claimed=False,scope='Exact first-read direct control flow and separately identified bounded linked-character candidates; dynamic overlays and computed targets still require evidence')
    (ROOT/'evidence/saturn_static_flow_closure.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
if __name__=='__main__':main()
