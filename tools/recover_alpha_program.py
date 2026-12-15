#!/usr/bin/env python3
"""Recover the original Alpha module with its own checked, split-code profile.

This is a recovery tool, not a playable-game acceptance claim. The original
PS2 native services remain an explicit inventory until implemented and tested.
The upstream translator is adapted in memory and is never modified on disk.
"""
import argparse
import hashlib
import json
import os
from pathlib import Path
import shutil
import struct
import sys

from recover_gold_program import adapted_module
from verified_module import load_module

ROOT = Path(__file__).resolve().parents[1]
UPSTREAM = ROOT / 'third_party/hsfa/src/hsfa'
BASE, START = 0x1F0000, 0x80
SOUND = (0x41A00, 0x61550)
HEADER = (0x336F574D, 2, BASE, 0x1F1BC0, 0x12BE00, 0xA80, 0x50DA00)


def configure(work):
    source, buf = load_module(206)
    if struct.unpack_from('<7I', buf) != HEADER:
        raise ValueError('Alpha module layout changed')
    digest = hashlib.sha256(buf).hexdigest()
    _, menu = load_module(203)
    row = struct.unpack_from('<45I', menu, 0x13690)
    if (row[3], row[4], row[-1]) != (206, 0x664000, 0x1F1FE0):
        raise ValueError('Original Alpha launcher record changed')
    os.environ.update(MODULE='ro3', MEMMODE='cps2', EXTRACT_MODULES=str(source.parent),
                      TRAVAIL=str(work), ANIM_CACHE=str(work/'anims'))
    sys.path.insert(0, str(UPSTREAM))
    import mips
    original_decode = mips.decode
    normalized = {}
    sound_aliases = {}
    for lo,hi in ((START,SOUND[0]),(SOUND[1],HEADER[3])):
        for x in original_decode(buf,lo,hi):
            if x.m!='lw' or x.imm!=0x2790:
                continue
            before,load,offset,add,access=list(original_decode(buf,x.va-4,x.va+16))
            if not (before.m=='lui' and before.rt==load.rs and before.imm==0x1A
                    and offset.m=='ori' and offset.rs==0 and offset.rt==1
                    and 0xC000<=offset.imm<0xD000
                    and add.m=='addu' and {add.rs,add.rt}=={load.rt,1}
                    and access.m in ('lb','sb') and access.rs==add.rd and access.simm==0):
                raise ValueError(f'Unrecognized original Alpha sound-pointer use {x.va:x}')
            physical=0x660001+2*(offset.imm-0xC000)
            normalized[load.va]=(0x0F<<26)|(load.rt<<16)|0x66
            normalized[add.va]=(0x0F<<26)|(add.rd<<16)|(physical>>16)
            normalized[access.va]=(access.w&0xFFFF0000)|(physical&0xFFFF)
            sound_aliases[f'{access.va:06x}']=dict(z80=offset.imm,ps2_bus=physical,
                native_bus=0x618001+2*(offset.imm-0xC000))
    if len(sound_aliases)!=19:
        raise ValueError('Original Alpha sound-pointer inventory changed')

    def decode_normalized(data,start=0,end=None):
        for x in original_decode(data,start,end):
            yield mips.Ins(x.va,normalized[x.va]) if data[:28]==buf[:28] and x.va in normalized else x

    def decode_main(data, start=0, end=None):
        end = len(data) if end is None else end
        if data[:28] != buf[:28] or end-start <= 0x4000:
            yield from decode_normalized(data, start, end)
            return
        # One translation/assembly unit preserves branches and indexed tables
        # across the Z80 hole. Never concatenate two separately linked images.
        for lo, hi in ((START, SOUND[0]), (SOUND[1], HEADER[3])):
            if max(lo, start) < min(hi, end):
                yield from decode_normalized(data, max(lo, start), min(hi, end))

    mips.CODE0 = START
    mips.decode = decode_main
    audit = {}
    adapted_module('extra_regs', [('0x22de0 if end == 0x3bf140 else 0x22b00', '0x80', 2)], audit)
    translate = adapted_module('translate', [
        ('0x22de0 if end==0x3bf140 else 0x22b00', '0x80', 1),
        ('0x22de0 if _e==0x3bf140 else 0x22b00', '0x80', 1),
        ('return PORT_RAM + 0x80000 + (rel - 0x50000)',
         'return PORT_RAM + 0x100000 + (rel - 0x50000)', 1),
        ("        if m=='bgez' and st.get(ins.rs) and st[ins.rs].kind=='arithi' \\",
         """        if ins.va==0xDB3E8 and m=='bltz':
            value=st.get(ins.rs)
            if not value or value.kind!='arithi' or value.val!=('add',6,-1) or out[-1][1]!='SUBQ.W #1,D6':
                raise ValueError('Alpha bounded column-loop exit idiom changed')
            out.append((ins.va,'BMI (cible %08x)  [original signed counter exit]'%(ins.va+4+ins.simm*4),[0x6b00]))
            pend=None;i+=1;continue
        if m=='bgez' and st.get(ins.rs) and st[ins.rs].kind=='arithi' \\""", 1),
        ("                if src and src.kind=='tblent':",
         """                if ins.va in (0xCA7AC,0x1B46F8) and src and src.kind=='tblidx':
                    tbl,ix,scale=src.val
                    expected={0xCA7AC:0x4B592C,0x1B46F8:0x4B7D5C}[ins.va]
                    if (tbl,ix,scale,am)!=(expected,0,1,0):
                        raise ValueError('Alpha sprite-frame address idiom changed')
                    address=addr_to_68k(tbl)
                    if address is None:raise ValueError('Unmapped Alpha sprite-frame table')
                    out.append((ins.va,'LEA $%06x.L,A0 ; ADDA.W D0,A0  [original indexed frame address]'%address,
                                [0x41f9,address>>16,address&0xffff,0xd0c0]))
                    for r,sy in list(st.items()):
                        if sy and sy.kind=='an' and sy.val[0]==am:st[r]=None
                    REG68[nm]=None;i+=1;continue
                if src and src.kind=='tblent':""", 1),
    ], audit)
    translate._RAM_CACHE[bytes(buf[:32])] = 0x60
    # Private state must not alias the native game RAM at FF0000. Alpha's
    # original BSS gap is 0xF2600 bytes, unlike the Alpha 3 engine's layout.
    # This project-owned reservation is documented in the generated profile.
    translate.PORT_RAM = 0xE00000
    adapted_module('assemble', [('unresolved+=1',
        "unresolved+=1; print('ALPHA_UNRESOLVED', hex(it.va), it.kind, it.mn, 'target', it.tgt, 'table', it.table, 'entry', locals().get('e'), flush=True)", 10)], audit)
    import profils
    helpers = {0x80:'movem_push', 0x3E0:'movem_pop', 0x740:'andi_ccr',
               0x910:'abcd', 0x7C0:'sbcd'}
    _, upper = load_module(350)
    reference = dict(movem_push=0x22B00, movem_pop=0x22E60, andi_ccr=0x231C0,
                     abcd=0x234A0, sbcd=0x23350)

    def helper_words(data, at):
        words = []
        for x in original_decode(data, at, at+0x1000):
            words.append(x.w & 0xFC000000 if x.op in (2, 3)
                         else x.w & 0xFFFF0000 if x.op == 15 else x.w)
            if x.m == 'jr' and x.rs == 31:
                words.append(struct.unpack_from('<I', data, x.va+4)[0])
                return words
        raise ValueError('Unterminated original Alpha compiler helper')

    for at, name in helpers.items():
        if name in reference and helper_words(buf, at) != helper_words(upper, reference[name]):
            raise ValueError('Original compiler helper differs: '+name)
    # Addresses are verified against the original launcher context and the
    # scheduler's complete instruction sequences, not an Alpha 3 displacement.
    checks = {0x2A28:0xA060820E, 0x2A34:0x24638000, 0x2C4C:0xAC648204, 0x38B0:0x24648000,
              0xCA7AC:0xAC641100,0x1B46F8:0xAC431100,
              0xDB3E8:0x04600011,
              0x2018:0xAC430004, 0x2054:0xAC430010}
    for at, word in checks.items():
        if struct.unpack_from('<I', buf, at)[0] != word:
            raise ValueError(f'Original Alpha scheduler/context changed: {at:x}')
    profils.P = dict(fichier=source.name, va_reset=0x22190, va_frame=0x2A00,
        va_init=0x2820, irq2=0x2DD0, sauve_regs=(0x42B0,0x44E0),
        hooks=str(work/'native_hooks.json'),
        manette={0x1B2C4:(1,0x50,0x4BA), 0x1B2E8:(2,0x54,0x8BA)},
        aides={BASE+k:v for k,v in helpers.items()}, be48=0, musique=None,
        objets_intro=None, palettes=None, mains=False, travail=str(work), sortie='roms_ro1')
    profils.NOM = 'ro1'
    # Alpha's original frame entry clears the VBL work-inhibit byte before
    # scanning tasks. The VBL sets it again; its queue consumer refuses work
    # while it is set. The Alpha 3 scheduler profile does not have this field.
    # Retain the original frame-entry operation in this profile's replacement
    # scheduler (source byte 820E becomes 820F in the CPS2 memory view).
    kernel68k = adapted_module('kernel68k', [
        ("a.L('boucle')\n    a.emit(0x3c39)",
         "a.L('boucle')\n    a.emit(0x422d, 0x820f)  # Alpha frame-entry work-inhibit clear\n    a.emit(0x3c39)", 1),
    ], audit)
    kernel68k.TCB, kernel68k.CURTCB = 0x8000, 0x8204
    import assets_natifs as assets
    assets.N_SITE = assets.N_PERSO = assets.N_FIN = 0
    assets.NATIF_SITE = assets.NATIF_PERSO = assets.T_FIN = None
    assets.FIXES = {}; assets.SITES = {}; assets.SITES_DYN = {}; assets.PERSO_JOUEUR = {}
    import census
    census.RO3 = str(source)
    os.environ['MODULE'] = 'ro1'
    recovery = adapted_module('mame_test', [
        ('PR + 0x80000', 'PR + 0x100000', 2),
        ('0x102d, 0x0062, 0x7200', '0x102d, 0x005a, 0x7200', 1),
        ('keys = sorted(keys)',
         'keys = sorted(k for k in keys if not 0x231A00 <= k < 0x251550)', 1),
        ('R1 = recopie(0x61F3F0, 0xe188, 256, 0x200, True)',
         "R1 = recopie(0x61F3F0, 0xe188, 256, 0x200, True) if P['mains'] else []", 1),
        ('R2 = recopie(0x63A9F0, 0xed88, 64, 0x80, False)',
         "R2 = recopie(0x63A9F0, 0xed88, 64, 0x80, False) if P['mains'] else []", 1),
    ], audit)
    targets = sorted({x.tgt-BASE for x in decode_main(buf, START, HEADER[3]) if x.m=='jal'})
    native = [t for t in targets if START <= t < HEADER[3] and not SOUND[0] <= t < SOUND[1]
              and recovery.native_at(buf,t)]
    hooks = {f'{t:x}':dict(type='natif du module', sites=[]) for t in native}
    for x in decode_main(buf, START, HEADER[3]):
        if x.m == 'jal' and f'{x.tgt-BASE:x}' in hooks:
            hooks[f'{x.tgt-BASE:x}']['sites'].append(f'{x.va:x}')
    (work/'native_hooks.json').write_text(json.dumps(hooks,indent=2)+'\n',encoding='utf-8')
    assemble = recovery.assemble

    def checked_assemble(*args, **kwargs):
        items, words, unresolved = assemble(*args, **kwargs)
        if unresolved:
            raise ValueError(f'Alpha recovery has {unresolved} unresolved entries; executable refused')
        if any(SOUND[0] <= it.va < SOUND[1] for it in items):
            raise ValueError('Sound CPU leaked into the main CPU image')
        return items, words, unresolved

    recovery.assemble = checked_assemble
    details = dict(module=206, game='alpha', source_sha256=digest, ram_base=0x600000,
        launcher_row_offset=0x13690, original_entrypoint=row[-1],
        main_ranges=[[START,SOUND[0]],[SOUND[1],HEADER[3]]],
        excluded_sound_range=list(SOUND), adapters=audit, native_services=native,
        sound_pointer_aliases=sound_aliases,
        helper_bodies_verified=5,
        upstream_helper_correction='File 0x7C0 is SBCD, not ROXR; complete original body matches Upper SBCD',
        private_state_reservation=[0xE00000,0xF30000],
        private_state_regions=[dict(source=[0x50DA00,0x600000],native=[0xE00000,0xEF2600]),
                               dict(source=[0x650000,0x680000],native=[0xF00000,0xF30000])],
        task_creation_slot='Fixed-slot CreateThread at 0x3528 uses D0; free-list CreateThread at 0x36AC uses A1, with D0 as task payload.',
        task_table_displacement=kernel68k.TCB,current_task_displacement=kernel68k.CURTCB,
        frame_entry_work_inhibit=dict(source_instruction=0x2A28,original_displacement=0x820E,
                                      native_displacement=0x820F,operation='clear byte before task scan'),
        playable=False, scope='Original Alpha recovery only; all services and gameplay require validation')
    (work/'profile.json').write_text(json.dumps(details,indent=2)+'\n',encoding='utf-8')
    return recovery, details


def retain(work):
    names = ['sz3ud.03c','sz3ud.04c','sz3.05c','sz3.06c','sz3.07c','sz3.08c','sz3.09c','sz3.10b']
    pieces = [(work/'roms_ro1/sfa3ud'/name).read_bytes() for name in names]
    if any(len(p) != 0x80000 for p in pieces):
        raise ValueError('Incomplete recovered Alpha program sections')
    swapped = b''.join(pieces)
    program = bytearray(len(swapped)); program[::2]=swapped[1::2]; program[1::2]=swapped[::2]
    mapping = (work/'carte_image.txt').read_text(encoding='utf-8')
    rows = [line.split(maxsplit=2) for line in mapping.splitlines()]
    if any(SOUND[0] <= int(r[1],16) < SOUND[1] for r in rows):
        raise ValueError('Original sound CPU was translated into the main image')
    raw_hash=hashlib.sha256(program).hexdigest()
    # Only the free-list allocation path uses A1 to identify the new slot. The
    # fixed-slot path must retain D0. Wrap this one original syscall site,
    # preserving the task's D0 payload and leaving the shared scheduler intact.
    calls=[int(r[0],16) for r in rows if int(r[1],16)==0x36AC]
    if len(calls)!=1:raise ValueError('Original Alpha free-list syscall map changed')
    call=calls[0];opcode=struct.unpack_from('>H',program,call)[0]
    if opcode==0x6100:
        target=call+2+struct.unpack_from('>h',program,call+2)[0]
        if target!=0xB00:raise ValueError('Unexpected Alpha task-creation target')
        struct.pack_into('>h',program,call+2,0x880-(call+2))
    elif opcode==0x4EB9:
        if struct.unpack_from('>I',program,call+2)[0]!=0xB00:
            raise ValueError('Unexpected Alpha task-creation target')
        struct.pack_into('>I',program,call+2,0x880)
    else:raise ValueError('Unexpected Alpha free-list syscall instruction')
    bridge=bytes.fromhex('48E7800030094EB900000B004CDF00014E75')
    if any(program[0x880:0x880+len(bridge)]):
        raise ValueError('Alpha private helper reservation is occupied')
    program[0x880:0x880+len(bridge)]=bridge
    out = ROOT/'cache/anthology/recovered_ro1'; out.mkdir(parents=True,exist_ok=True)
    for name in ['carte_image.txt','chutes.json','ext_liste.txt','profile.json','native_hooks.json']:
        shutil.copy2(work/name,out/name)
    (out/'program.bin').write_bytes(program)
    entries = {v[0] for v in struct.iter_unpack('>I',program[4:0x100])
               if 0 < v[0] < len(program) and not v[0]&1}
    (out/'entries.txt').write_text(''.join(f'{e:06x}\n' for e in sorted(entries)),encoding='utf-8')
    report = json.loads((work/'profile.json').read_text(encoding='utf-8'))
    report.update(program_sha256=hashlib.sha256(program).hexdigest(),program_bytes=len(program),
        raw_recovery_sha256=raw_hash,
        free_list_task_bridge=dict(original_source=0x36AC,call_pc=call,
            helper_pc=0x880,helper_bytes=bridge.hex(),reservation=[0x880,0x880+len(bridge)]),
        assembly_unresolved=0,mapped_instructions=len(rows),
        source_register_write_losses=json.loads((work/'chutes.json').read_text()),
        generated_service_stubs_verified=False,playable=False)
    (ROOT/'evidence/alpha_program_recovery.json').write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8')
    (ROOT/'src/alpha_program.h').write_text(
        '// Generated from the fingerprinted original Alpha recovery.\n#pragma once\nnamespace alpha {\n'
        f'inline constexpr char alphaProgramSHA[]="{report["program_sha256"]}";\n}}\n',encoding='utf-8')
    print(json.dumps({k:report[k] for k in ['program_sha256','program_bytes','assembly_unresolved','mapped_instructions','playable']},indent=2))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--work',type=Path,default=Path('/tmp/alpha-program-recovery'))
    parser.add_argument('--analyze-only',action='store_true')
    args = parser.parse_args(); work=args.work.resolve(); work.mkdir(parents=True,exist_ok=True)
    recovery, details = configure(work)
    print(json.dumps(details,indent=2),flush=True)
    if not args.analyze_only:
        sys.argv=['mame_test.py']; recovery.main(); retain(work)


if __name__ == '__main__':
    main()
