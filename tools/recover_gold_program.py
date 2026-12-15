#!/usr/bin/env python3
"""Recover Anthology module 526 in an isolated, fingerprinted Gold profile.

The pinned upstream only has executable profiles for ro3/ro5/ro9. This adapter
keeps those sources unchanged and supplies Gold's own layout. Unimplemented PS2
services are inventoried explicitly; producing this image is NOT gameplay proof.
"""
import argparse
import hashlib
import importlib.util
import json
import os
from pathlib import Path
import shutil
import struct
import sys

ROOT = Path(__file__).resolve().parents[1]
UPSTREAM = ROOT / 'third_party/hsfa/src/hsfa'
BASE = 0x1F0000
START = 0x80
SOUND = (0x2D1750, 0x2F4C70)
HEADER = (0x336F574D, 7, BASE, 0x2F5340, 0x29D800, 0xB00, 0x782B80)


def adapted_module(name, replacements, audit):
    path = UPSTREAM / (name + '.py')
    original = path.read_text(encoding='utf-8')
    source = original
    for old, new, count in replacements:
        if source.count(old) != count:
            raise ValueError(f'Pinned adapter no longer matches {name}: {old}')
        source = source.replace(old, new)
    module = importlib.util.module_from_spec(importlib.util.spec_from_file_location(name, path))
    sys.modules[name] = module
    exec(compile(source, str(path), 'exec'), module.__dict__)
    audit[name] = dict(source_sha256=hashlib.sha256(original.encode()).hexdigest(),
                       adapter_sha256=hashlib.sha256(source.encode()).hexdigest(),
                       replacements=sum(n for _, _, n in replacements))
    return module


def configure(work):
    source = ROOT / 'cache/anthology/modules/X_0526.dec'
    buf = source.read_bytes()
    records = json.loads((ROOT/'evidence/anthology_afs_manifest.json').read_text(encoding='utf-8'))
    record = next(r for r in records if r['index'] == 526)
    digest = hashlib.sha256(buf).hexdigest()
    if digest != record['decoded_sha256'] or struct.unpack_from('<7I', buf) != HEADER:
        raise ValueError('Gold source module identity changed')
    os.environ.update(MODULE='ro3', MEMMODE='cps2', EXTRACT_MODULES=str(source.parent),
                      TRAVAIL=str(work), ANIM_CACHE=str(work/'anims'))
    sys.path.insert(0, str(UPSTREAM))
    import mips
    original_decode = mips.decode
    # Gold uses the launcher's pointer to the Z80's byte-addressed RAM at
    # 001A2790, while its other sound writes use the equivalent 68K bus alias.
    # Normalize only the complete, fingerprinted constant-address sequences;
    # never remove the handshake or synthesize a ready response.
    sound_aliases = {}
    normalized = {}
    for x in original_decode(buf, START, SOUND[0]):
        if x.m != 'lw' or x.imm != 0x2790:
            continue
        before, load, offset, add, access = list(original_decode(buf,x.va-4,x.va+16))
        if not (before.m=='lui' and before.rt==load.rs and before.imm==0x1A
                and offset.m=='ori' and offset.rs==0 and offset.rt==1
                and 0xC000<=offset.imm<0xD000
                and add.m=='addu' and {add.rs,add.rt}=={load.rt,1}
                and access.m in ('lb','sb') and access.rs==add.rd and access.simm==0):
            raise ValueError(f'Unrecognized Gold sound pointer use: {x.va:x}')
        physical = 0x860001 + 2*(offset.imm-0xC000)
        normalized[load.va]=(0x0F<<26)|(load.rt<<16)|0x86
        # Keep this as the translator's supported LUI + absolute byte-access
        # form. LUI/ADDIU produced a symbolic constant destination whose stores
        # were silently omitted (including all three sound-startup writes).
        # This only rewrites the host address expression, not the source byte.
        normalized[add.va]=(0x0F<<26)|(add.rd<<16)|(physical>>16)
        normalized[access.va]=(access.w&0xFFFF0000)|(physical&0xFFFF)
        sound_aliases[f'{access.va:06x}']={'z80':offset.imm,'ps2_bus':physical,
                                        'native_bus':0x618001+2*(offset.imm-0xC000)}
    if len(sound_aliases)!=23:
        raise ValueError('Gold sound pointer inventory changed')

    def decode_normalized(data, start=0, end=None):
        for x in original_decode(data,start,end):
            if data[:28]==buf[:28] and x.va in normalized:
                yield mips.Ins(x.va,normalized[x.va])
            else:
                yield x

    def decode_main(data, start=0, end=None):
        if data[:28] != buf[:28] or (end is not None and end-start<=0x4000):
            yield from decode_normalized(data, start, end)
            return
        end = len(data) if end is None else end
        for lo, hi in ((START, SOUND[0]),):
            if max(lo, start) < min(hi, end):
                yield from decode_normalized(data, max(lo, start), min(hi, end))

    mips.CODE0 = START
    mips.decode = decode_main
    audit = {}
    # These upstream scans otherwise omit the early Gold program and allocate
    # temporary guest registers using Alpha 3's start address.
    adapted_module('extra_regs', [('0x22de0 if end == 0x3bf140 else 0x22b00', '0x80', 2)], audit)
    translate = adapted_module('translate', [
        ('0x22de0 if end==0x3bf140 else 0x22b00', '0x80', 1),
        ('0x22de0 if _e==0x3bf140 else 0x22b00', '0x80', 1),
        ("            if nm and nm[0]=='A' and m=='sw':\n",
         """            if ins.va in GOLD_MASK24_STORES:
                # Gold stores an animation ID in the high byte of this data
                # pointer. The original dsll32/dsrl32 pair removes that byte.
                # Preserve guest flags and registers, then relocate the pointer.
                assert nm==('A',0) and m=='sw' and DPTR_FIX.get(0)
                out.append((ins.va,'Gold packed animation pointer: mask 24 bits; JSR CONV_A0',
                    [0x40e7,0x2f08,0x0297,0x00ff,0xffff,0x205f,0x44df,0x4eb8,DPTR_FIX[0]]))
                for r,sy in list(st.items()):
                    if sy and sy.kind=='an' and sy.val[0]==0: st[r]=None
                REG68[nm]=None; i+=1; continue
            if nm and nm[0]=='A' and m=='sw':
""", 1),
    ], audit)
    pointer_masks=(0x350DC,0x63F20,0x95B84,0x186A84)
    mask_words=(0x3C027000,0x8C421100,0x00021A3C,
                0x00031A3E,0x3C027000,0xAC431100)
    for at in pointer_masks:
        if struct.unpack_from('<6I',buf,at-20)!=mask_words:
            raise ValueError(f'Gold packed-pointer mask changed: {at:x}')
    translate.GOLD_MASK24_STORES=set(pointer_masks)
    translate._RAM_CACHE[bytes(buf[:32])] = 0x80
    # The two routines after the sound CPU are original PS2 ADX/SPU services,
    # not guest 68K. Their call sites stay in the native-service audit.
    translate.code_end_translate = lambda data: SOUND[0]
    adapted_module('assemble', [('unresolved+=1',
        "unresolved+=1; print('GOLD_UNRESOLVED', hex(it.va), it.kind, it.mn, 'target', it.tgt, 'table', it.table, 'entry', locals().get('e'), flush=True)", 10)], audit)
    import profils
    # Helpers are original module FILE offsets; the translator expects runtime
    # addresses. Compare each COMPLETE body with the verified Upper helper.
    helpers = {0x2B30E0:'movem_push', 0x2B3440:'movem_pop',
               0x2B37A0:'andi_ccr', 0x2B3970:'abcd', 0x2B3820:'sbcd'}
    upper = (source.parent/'X_0350.dec').read_bytes()
    upper_entries = dict(movem_push=0x22B00,movem_pop=0x22E60,andi_ccr=0x231C0,
                         abcd=0x234A0,sbcd=0x23350)
    def helper_words(data, at):
        words=[]
        for x in original_decode(data,at,at+0x1000):
            words.append(x.w&0xFC000000 if x.op in (2,3) else x.w&0xFFFF0000 if x.op==15 else x.w)
            if x.m=='jr' and x.rs==31:
                words.append(struct.unpack_from('<I',data,x.va+4)[0])
                return words
        raise ValueError('Unterminated helper')
    for at, name in helpers.items():
        if helper_words(buf,at)!=helper_words(upper,upper_entries[name]):
            raise ValueError(f'Gold helper differs from verified semantic profile: {name}')
    profils.P = dict(fichier=source.name, va_reset=0x4F50, va_frame=0xFA10,
        va_init=0xF870, irq2=0xFD70, sauve_regs=(0x109C0,0x10BF0),
        hooks=str(work/'native_hooks.json'),
        manette={0xC3C28:(1,0x58,0x49A),0xC3C4C:(2,0x5C,0x89A)},
        aides={BASE+k:v for k,v in helpers.items()},
        be48=0, musique=None, objets_intro=None, palettes=None, mains=False,
        travail=str(work), sortie='roms_ro6')
    profils.NOM = 'ro6'
    import kernel68k
    # The original frame scanner and CreateThread both address A5-0x7FC8;
    # the frame scanner stores its current task at A5-0x7DC4.
    for at, word in {0xFA44:0x24638038,0xFC5C:0xAC64823C,0x10200:0x24648038,
                     0x103B0:0x8C43823C,0x10650:0x8C43823C}.items():
        if struct.unpack_from('<I',buf,at)[0]!=word:
            raise ValueError('Gold task table source instruction changed')
    kernel68k.TCB = 0x8038
    kernel68k.CURTCB = 0x823C
    import assets_natifs as assets
    assets.N_SITE = assets.N_PERSO = assets.N_FIN = 0
    assets.NATIF_SITE = assets.NATIF_PERSO = assets.T_FIN = None
    assets.FIXES = {}; assets.SITES = {}; assets.SITES_DYN = {}; assets.PERSO_JOUEUR = {}
    import census
    census.RO3 = str(source)
    os.environ['MODULE'] = 'ro6'
    recovery = adapted_module('mame_test', [
        ('keys = sorted(keys)',
         'keys = sorted(k for k in keys if k < 0x4C1750)', 1),
        ('R1 = recopie(0x61F3F0, 0xe188, 256, 0x200, True)',
         "R1 = recopie(0x61F3F0, 0xe188, 256, 0x200, True) if P['mains'] else []", 1),
        ('R2 = recopie(0x63A9F0, 0xed88, 64, 0x80, False)',
         "R2 = recopie(0x63A9F0, 0xed88, 64, 0x80, False) if P['mains'] else []", 1),
    ], audit)
    targets = sorted({x.tgt-BASE for x in decode_main(buf, START, HEADER[3]) if x.m=='jal'})
    native = [t for t in targets if START <= t < HEADER[3] and not SOUND[0]<=t<SOUND[1]
              and recovery.native_at(buf,t)]
    # This is a five-call guest-code relay, just above upstream's 24-instruction
    # heuristic. Its complete body contains only prologue, constant calls and
    # return; retaining it is required for the game's state dispatcher.
    relay = list(original_decode(buf,0x181D60,0x181DC8))
    if len(relay)!=26 or [x.va for x in relay if x.m=='jalr'] != [0x181D70,0x181D80,0x181D90,0x181DA0,0x181DB0]:
        raise ValueError('Gold guest relay identity changed')
    native.remove(0x181D60)
    hooks = {f'{t:x}':dict(type='natif du module', sites=[]) for t in native}
    for x in decode_main(buf, START, HEADER[3]):
        if x.m=='jal' and f'{x.tgt-BASE:x}' in hooks:
            hooks[f'{x.tgt-BASE:x}']['sites'].append(f'{x.va:x}')
    (work/'native_hooks.json').write_text(json.dumps(hooks,indent=2)+'\n',encoding='utf-8')
    assemble = recovery.assemble
    def checked_assemble(*args, **kwargs):
        items, words, unresolved = assemble(*args, **kwargs)
        if unresolved:
            for table, entries in translate.TABLES.items():
                for entry in entries:
                    target=entry-BASE
                    if entry and (target in native or not START<=target<HEADER[3] or SOUND[0]<=target<SOUND[1]):
                        print(f'GOLD_UNRESOLVED_TABLE table={table:06x} target={target:06x}',flush=True)
            raise ValueError(f'Gold recovery has {unresolved} unresolved entries; refusing executable output')
        return items, words, unresolved
    recovery.assemble = checked_assemble
    details = dict(module=526, game='alpha2gold', source_sha256=digest, ram_base=0x800000,
        main_ranges=[[START,SOUND[0]]], excluded_sound_range=list(SOUND),
        native_audio_services_range=[SOUND[1],HEADER[3]],
        adapters=audit, native_services=native, helper_bodies_verified=len(helpers),
        retained_guest_relays=[0x181D60], playable=False,
        task_table_displacement=kernel68k.TCB,current_task_displacement=kernel68k.CURTCB,
        sound_pointer_aliases=sound_aliases,
        packed_pointer_masks=[f'{at:06x}' for at in pointer_masks],
        scope='Gold-only recovery; native services, resources, sound and gameplay require separate validation')
    (work/'profile.json').write_text(json.dumps(details,indent=2)+'\n',encoding='utf-8')
    return recovery, details


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--work',type=Path,default=ROOT/'build/gold_recovery')
    parser.add_argument('--analyze-only',action='store_true')
    args=parser.parse_args(); work=args.work.resolve(); work.mkdir(parents=True,exist_ok=True)
    recovery, details=configure(work)
    print(json.dumps(details,indent=2),flush=True)
    if not args.analyze_only:
        sys.argv=['mame_test.py']
        recovery.main()
        retain(work)


def retain(work):
    """Retain rebuild inputs only after checking Gold's code/data boundaries."""
    out=ROOT/'cache/anthology/recovered_ro6';out.mkdir(parents=True,exist_ok=True)
    names=['sz3ud.03c','sz3ud.04c','sz3.05c','sz3.06c','sz3.07c','sz3.08c','sz3.09c','sz3.10b']
    pieces=[(work/'roms_ro6/sfa3ud'/name).read_bytes() for name in names]
    if any(len(p)!=0x80000 for p in pieces):raise ValueError('Incomplete Gold program sections')
    swapped=b''.join(pieces)
    program=bytearray(len(swapped));program[::2]=swapped[1::2];program[1::2]=swapped[::2]
    mapping=(work/'carte_image.txt').read_text(encoding='utf-8')
    rows=[line.split(maxsplit=2) for line in mapping.splitlines()]
    if any(SOUND[0]<=int(r[1],16)<HEADER[3] for r in rows):
        raise ValueError('Sound/service code leaked into main program')
    if (work/'ext_liste.txt').read_text().strip():raise ValueError('Unexpected Gold external sections')
    for name in ['carte_image.txt','chutes.json','ext_liste.txt','profile.json','native_hooks.json']:
        shutil.copy2(work/name,out/name)
    (out/'program.bin').write_bytes(program)
    # Recovery changes instruction addresses. Export service sites from their
    # original PS2 instruction identities, rather than retaining stale PCs.
    def site(source):
        found=[int(row[0],16) for row in rows if int(row[1],16)==source]
        if not found:raise ValueError(f'Missing Gold service source {source:x}')
        return min(found)
    for source,expected in ((0xF92C,bytes.fromhex('13FC0088')),
                            (0xF940,bytes.fromhex('4239')),
                            (0xF958,bytes.fromhex('13FC00FF'))):
        at=site(source)
        if program[at:at+len(expected)]!=expected:
            raise ValueError(f'Gold sound-startup write lost at original {source:x}')
        address=int.from_bytes(program[at+len(expected):at+len(expected)+4],'big')&0xFFFFFF
        if address!={0xF92C:0x619FFB,0xF940:0x619FFD,0xF958:0x619FFF}[source]:
            raise ValueError('Gold sound-startup address changed')
    service_entry,service_done=site(0x2C9764),site(0x2C9AA0)
    versus_done=site(0x2CE6F8)
    (ROOT/'src/gold_service_hooks.txt').write_text(f'{service_entry:06X}\n{service_done:06X}\n{versus_done:06X}\n')
    (ROOT/'src/gold_program.h').write_text(
        '// Generated from fingerprinted original Gold recovery inputs.\n#pragma once\n#include <cstdint>\n'
        'namespace alpha {\n'
        f'inline constexpr char goldProgramSHA[]="{hashlib.sha256(program).hexdigest()}";\n'
        f'inline constexpr uint32_t goldSettingsEntry=0x{service_entry:X},goldSettingsDone=0x{service_done:X};\n'
        f'inline constexpr uint32_t goldFlagReader=0x{site(0x2C9C00):X};\n'
        f'inline constexpr uint32_t goldHumanInitialize=0x{site(0x2CD9BC):X};\n'
        f'inline constexpr uint32_t goldVersusInitDone=0x{versus_done:X};\n'
        f'inline constexpr uint32_t goldVersusActorCopies[]={{0x{site(0x12FE44):X},0x{site(0x132F44):X}}};\n'
        '}\n')
    entries={v[0] for v in struct.iter_unpack('>I',program[4:0x100]) if 0<v[0]<len(program) and not v[0]&1}
    (out/'entries.txt').write_text(''.join(f'{e:06x}\n' for e in sorted(entries)))
    report=json.loads((work/'profile.json').read_text())
    report.update(program_sha256=hashlib.sha256(program).hexdigest(),program_bytes=len(program),
        assembly_unresolved=0,mapped_instructions=len(rows),source_register_write_losses=json.loads((work/'chutes.json').read_text()),
        generated_service_stubs_verified=False,playable=False)
    (ROOT/'evidence/gold_program_recovery.json').write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps({k:report[k] for k in ['program_sha256','program_bytes','assembly_unresolved','mapped_instructions','playable']},indent=2))


if __name__=='__main__': main()
