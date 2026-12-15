#!/usr/bin/env python3
"""Recover Gem Fighter's original split main program, with checked adapters.

The source module and upstream translator remain immutable. This stage only
recovers code; native execution, original services and content need validation.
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

ROOT=Path(__file__).resolve().parents[1]
UPSTREAM=ROOT/'third_party/hsfa/src/hsfa'
BASE,START=0x1F0000,0x80
SOUND=(0x21E0,0x2C980)
HEADER=(0x336F574D,8,BASE,0x239EC0,0x222000,0xA80,0x64BF00)


def leaf_entries(buf,decode):
    """Original data-referenced state setters omitted by the stack prologue heuristic."""
    candidates={v[0] for v in struct.iter_unpack('<I',buf[HEADER[3]:len(buf)//4*4])
                if v[0]%16==0 and BASE+SOUND[1]<=v[0]<BASE+HEADER[3]-44}
    found={}
    for address in sorted(candidates):
        at=address-BASE
        if buf[at-8:at] not in (bytes(8),struct.pack('<2I',0x03E00008,0)):continue
        a=list(decode(buf,at,at+44))
        if not (a[0].m=='lui' and a[0].imm!=0x7000 and
                a[1].m=='ori' and a[1].rs==a[0].rt and
                a[2].m=='lui' and a[2].imm==0x7000 and
                a[3].m=='lw' and a[3].rs==a[2].rt and a[3].imm==0x1118 and
                a[4].m=='sw' and a[4].rs==a[3].rt and a[4].rt==a[1].rt and a[4].simm==4 and
                a[5].m=='addiu' and a[5].rs==0 and 0<=a[5].simm<=255 and
                a[6].m=='lui' and a[6].imm==0x7000 and
                a[7].m=='lw' and a[7].rs==a[6].rt and a[7].imm==0x1118 and
                a[8].m=='sb' and a[8].rs==a[7].rt and a[8].rt==a[5].rt and a[8].simm==0x106 and
                a[9].m=='jr' and a[9].rs==31 and a[10].w==0):continue
        found[address]=dict(source_file=at,bytes=44,sha256=hashlib.sha256(buf[at:at+44]).hexdigest(),
            actor_state=(a[0].imm<<16)|a[1].imm,parameter=a[5].simm)
    table=struct.unpack_from('<13I',buf,0x57474C-BASE)
    if any(v not in found for v in table):raise ValueError('Original Gem Fighter special-state leaf table differs')
    return found


def configure(work):
    source,buf=load_module(536)
    if struct.unpack_from('<7I',buf)!=HEADER:raise ValueError('Gem Fighter source layout changed')
    _,menu=load_module(203);row=struct.unpack_from('<45I',menu,0x13AC8)
    if (row[3],row[4],row[-1])!=(536,0x6C4000,0x1F1D60):
        raise ValueError('Gem Fighter original loader identity changed')
    os.environ.update(MODULE='ro3',MEMMODE='cps2',EXTRACT_MODULES=str(source.parent),
                      TRAVAIL=str(work),ANIM_CACHE=str(work/'anims'))
    sys.path.insert(0,str(UPSTREAM))
    import mips
    original_decode=mips.decode
    leaves=leaf_entries(buf,original_decode)
    ranges=((START,SOUND[0]),(SOUND[1],HEADER[3]))
    normalized={};aliases={}
    for lo,hi in ranges:
        for x in original_decode(buf,lo,hi):
            if x.m!='lw' or x.imm!=0x2790:continue
            before,load,offset,add,access=list(original_decode(buf,x.va-4,x.va+16))
            if not (before.m=='lui' and before.rt==load.rs and before.imm==0x1A
                    and offset.m=='ori' and offset.rs==0 and offset.rt==1
                    and 0xC000<=offset.imm<0xD000
                    and add.m=='addu' and {add.rs,add.rt}=={load.rt,1}
                    and access.m in ('lb','sb') and access.rs==add.rd and access.simm==0):
                raise ValueError(f'Gem Fighter sound-pointer protocol changed: {x.va:x}')
            physical=0x6C0001+2*(offset.imm-0xC000)
            normalized[load.va]=(0xF<<26)|(load.rt<<16)|0x6C
            normalized[add.va]=(0xF<<26)|(add.rd<<16)|(physical>>16)
            normalized[access.va]=(access.w&0xFFFF0000)|(physical&65535)
            aliases[f'{access.va:06x}']=dict(z80=offset.imm,ps2_bus=physical,
                native_bus=0x618001+2*(offset.imm-0xC000))
    if not aliases:raise ValueError('Gem Fighter sound-pointer inventory is empty')

    def decode_normalized(data,start=0,end=None):
        for x in original_decode(data,start,end):
            yield mips.Ins(x.va,normalized[x.va]) if data[:28]==buf[:28] and x.va in normalized else x

    def decode_main(data,start=0,end=None):
        end=len(data) if end is None else end
        if data[:28]!=buf[:28] or end-start<=0x4000:
            yield from decode_normalized(data,start,end);return
        for lo,hi in ranges:
            if max(lo,start)<min(hi,end):yield from decode_normalized(data,max(lo,start),min(hi,end))

    mips.CODE0=START;mips.decode=decode_main
    audit={}
    adapted_module('extra_regs',[('0x22de0 if end == 0x3bf140 else 0x22b00','0x80',2)],audit)
    translate=adapted_module('translate',[
        ('0x22de0 if end==0x3bf140 else 0x22b00','0x80',1),
        ('0x22de0 if _e==0x3bf140 else 0x22b00','0x80',1),
        ('return PORT_RAM + 0x80000 + (rel - 0x50000)',
         'return PORT_RAM + 0x100000 + (rel - 0x50000)',1),
        ('    dst=_fixb(dst); src=_fixb(src)\n',
         '''    dst=_fixb(dst); src=_fixb(src)
    # Original Gem Fighter uses both legal 68000 address-register CMP forms.
    # Its pointer limit is relocated exactly like an immediate pointer store.
    if size=='L' and dst[0]=='A' and src[0]=='imm':
        value=src[1]&0xffffffff
        if MEMMODE=='cps2':
            mapped=addr_to_68k(value)
            if mapped is not None:value=mapped
        GEM_CMP_FORMS.add((size,dst,src))
        return [0xb1fc|((dst[1]&7)<<9),value>>16,value&0xffff], "CMPA.L #$%x,A%d"%(value,dst[1])
    if size in ('W','L') and dst[0]=='D' and src[0]=='A':
        GEM_CMP_FORMS.add((size,dst,src))
        return [0xb008|((dst[1]&7)<<9)|(SZN[size]<<6)|(src[1]&7)], "CMP.%s A%d,D%d"%(size,src[1],dst[1])
''',1),
    ],audit)
    translate.GEM_CMP_FORMS=set()
    # Gem Fighter alone has a base that is not a multiple of 0x80000.
    # Both its original entrypoint and absolute accesses establish 0x660000.
    translate._RAM_CACHE[bytes(buf[:32])]=0x66;translate.PORT_RAM=0xE00000
    adapted_module('assemble',[('unresolved+=1',
        "unresolved+=1; print('GEM_UNRESOLVED',hex(it.va),it.kind,it.mn,'target',it.tgt,flush=True)",10)],audit)
    import profils
    helpers={0x80:'movem_push',0x3E0:'movem_pop',0x740:'andi_ccr',0x7C0:'sbcd',0x910:'abcd'}
    _,upper=load_module(350)
    reference=dict(movem_push=0x22B00,movem_pop=0x22E60,andi_ccr=0x231C0,sbcd=0x23350,abcd=0x234A0)
    def body(data,at):
        result=[]
        for x in original_decode(data,at,at+0x1000):
            result.append(x.w&0xFC000000 if x.op in (2,3) else x.w&0xFFFF0000 if x.op==15 else x.w)
            if x.m=='jr' and x.rs==31:
                result.append(struct.unpack_from('<I',data,x.va+4)[0]);return result
        raise ValueError('Unterminated Gem Fighter compiler helper')
    for at,name in helpers.items():
        if body(buf,at)!=body(upper,reference[name]):raise ValueError('Gem Fighter compiler helper differs: '+name)
    checks={0x379A8:0xA0608208,0x379B4:0x24638000,0x37BCC:0xAC648204,
            0x37EEC:0xA0438208,0x1D98:0xAC430004,0x1DD4:0xAC430010}
    for at,word in checks.items():
        if struct.unpack_from('<I',buf,at)[0]!=word:raise ValueError(f'Gem Fighter scheduler/context changed: {at:x}')
    inputs=(0x3F458,0x3F47C)
    for at in inputs:
        if struct.unpack_from('<3I',buf,at-8)!=(0x3C02001F,0x24421020,0x0040F809):
            raise ValueError('Gem Fighter original player-input callback changed')
    profils.P=dict(fichier=source.name,va_reset=0x367E0,va_frame=0x37980,va_init=0x37580,
        irq2=0x37CE0,sauve_regs=(0x389E0,0x38C10),hooks=str(work/'native_hooks.json'),
        manette={inputs[0]:(1,0x5C,0x79A),inputs[1]:(2,0x60,0xB9A)},
        aides={BASE+k:v for k,v in helpers.items()},be48=0,musique=None,
        objets_intro=None,palettes=None,mains=False,travail=str(work),sortie='roms_ro7')
    profils.NOM='ro7'
    kernel=adapted_module('kernel68k',[("a.L('boucle')\n    a.emit(0x3c39)",
        "a.L('boucle')\n    a.emit(0x422d,0x8209)  # original Gem Fighter frame-entry work-inhibit clear\n    a.emit(0x3c39)",1)],audit)
    kernel.TCB=0x8000;kernel.CURTCB=0x8204
    import assets_natifs as assets
    assets.N_SITE=assets.N_PERSO=assets.N_FIN=0
    assets.NATIF_SITE=assets.NATIF_PERSO=assets.T_FIN=None
    assets.FIXES={};assets.SITES={};assets.SITES_DYN={};assets.PERSO_JOUEUR={}
    import census
    census.RO3=str(source);os.environ['MODULE']='ro7'
    recovery=adapted_module('mame_test',[
        ('PR + 0x80000','PR + 0x100000',2),
        ('keys = sorted(keys)',
         'keys = sorted(k for k in keys | GEM_LEAF_ENTRIES if not 0x1F21E0 <= k < 0x21C980)',1),
        ("    keys |= set(T._CODE_STARTS.get('set') or ())",
         "    T._CODE_STARTS['set'].update(GEM_LEAF_ENTRIES)\n    keys |= set(T._CODE_STARTS.get('set') or ())",1),
        ('R1 = recopie(0x61F3F0, 0xe188, 256, 0x200, True)',
         "R1 = recopie(0x61F3F0, 0xe188, 256, 0x200, True) if P['mains'] else []",1),
        ('R2 = recopie(0x63A9F0, 0xed88, 64, 0x80, False)',
         "R2 = recopie(0x63A9F0, 0xed88, 64, 0x80, False) if P['mains'] else []",1),
        ('    def ext(t):',
         "    SYSC[0x1F14B0]=0x840  # original Gem Fighter direction normalization\n    def ext(t):",1),
        ("    img[STUB_RTS:STUB_RTS+4] = bytes.fromhex('4e754e73')\n",
         """    img[STUB_RTS:STUB_RTS+4] = bytes.fromhex('4e754e73')
    if any(img[0x840:0x8A0]):raise ValueError('Gem Fighter input-service reservation overlaps generated data')
    directions=struct.unpack_from('<16H',buf,0x429F20-T.RUNTIME_BASE)
    if directions!=(0,1,2,2,4,5,6,6,8,9,10,10,8,9,10,10):
        raise ValueError('Original Gem Fighter direction normalization table changed')
    normalizer=[0x48e7,0x4080,0x3200,0x0241,0x000f,0xd241,
                0x0240,0xfff0,0x41f9,0,0x0880,0x8070,0x1000,
                0x4cdf,0x0102,0x4e75]
    struct.pack_into('>16H',img,0x840,*normalizer)
    struct.pack_into('>16H',img,0x880,*directions)
""",1),
        ('''            st2 = [0x48e7, 0xc000,                       # MOVEM.L D0-D1,-(SP)
                   0x102d, 0x0062, 0x7200,               # MOVE.B $62(A5),D0 ; MOVEQ #0,D1
                   0xe008 | (shift << 9), 0xe251,        # LSR.B #shift,D0 ; ROXR.W #1,D1
                   0x826d, src, 0x3b41, dst,             # OR.W src(A5),D1 ; MOVE.W D1,dst(A5)
                   0x4cdf, 0x0003, 0x4e75]               # MOVEM.L (SP)+,D0-D1 ; RTS
''',
         '''            # Gem Fighter's original input scan (file 2D328..2D650)
            # stores directions in 5C/60 low nibble, attacks in bits 8..10,
            # and Start in source byte 67 (native byte 66). Its native player
            # mapper (file 1080..1380, table execution 429F10) preserves
            # those attack bits: its masks are 0100, 0200 and 0400.
            st2 = [0x48e7,0xc000,0x102d,0x0066,0x7200,
                   0xe008|(shift<<9),0xe251,
                   0x826d,src,0x3b41,dst,0x4cdf,0x0003,0x4e75]
''',1),
    ],audit)
    recovery.GEM_LEAF_ENTRIES=set(leaves)
    targets=sorted({x.tgt-BASE for x in decode_main(buf,START,HEADER[3]) if x.m=='jal'})
    native=[t for t in targets if START<=t<HEADER[3] and not SOUND[0]<=t<SOUND[1] and recovery.native_at(buf,t)]
    hooks={f'{t:x}':dict(type='natif du module',sites=[]) for t in native}
    for x in decode_main(buf,START,HEADER[3]):
        if x.m=='jal' and f'{x.tgt-BASE:x}' in hooks:hooks[f'{x.tgt-BASE:x}']['sites'].append(f'{x.va:x}')
    (work/'native_hooks.json').write_text(json.dumps(hooks,indent=2)+'\n',encoding='utf-8')
    assemble=recovery.assemble
    def checked_assemble(*args,**kwargs):
        items,words,unresolved=assemble(*args,**kwargs)
        if unresolved:raise ValueError(f'Gem Fighter has {unresolved} unresolved assembly targets')
        if any(SOUND[0]<=it.va<SOUND[1] for it in items):raise ValueError('Gem Fighter Z80 leaked into main image')
        return items,words,unresolved
    recovery.assemble=checked_assemble
    report=dict(game='gemfighter',module=536,source_sha256=hashlib.sha256(buf).hexdigest(),header=list(HEADER),
        ram_base=0x660000,loader_record=0x13AC8,main_ranges=[list(x) for x in ranges],
        excluded_sound_range=list(SOUND),sound_pointer_aliases=aliases,helpers_verified=5,
        adapters=audit,native_services=native,task_table_displacement=0x8000,current_task_displacement=0x8204,
        frame_entry_work_inhibit=dict(source=0x379A8,original=0x8208,native=0x8209),
        player_input_callbacks=list(inputs),player_input_destinations=[0xFF879A,0xFF8B9A],
        player_input_sources=[0xFF805C,0xFF8060],start_byte=0xFF8066,
        player_input_packing='directions low nibble; three attacks preserved in bits 8..10; Start bit 15',
        native_input_masks=dict(source=0x429F10,values=list(struct.unpack_from('<8H',buf,0x429F10-BASE))),
        direction_normalizer=dict(original=0x14B0,callsite=0x7B71C,native=0x840,table=0x880,
            reservation=[0x840,0x8A0],original_table=0x429F20),
        verified_data_referenced_leaf_entries={f'{k:06x}':v for k,v in leaves.items()},
        private_state_regions=[dict(source=[HEADER[6],0x660000],native=[0xE00000,0xE14100]),
                               dict(source=[0x6B0000,0x6E0000],native=[0xF00000,0xF30000])],
        playable=False,scope='Original Gem Fighter recovery only; native execution and content remain unverified')
    (work/'profile.json').write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8')
    return recovery,report


def retain(work):
    out=ROOT/'cache/anthology/recovered_ro7';out.mkdir(parents=True,exist_ok=True)
    names=['sz3ud.03c','sz3ud.04c','sz3.05c','sz3.06c','sz3.07c','sz3.08c','sz3.09c','sz3.10b']
    parts=[(work/'roms_ro7/sfa3ud'/n).read_bytes() for n in names]
    if any(len(p)!=0x80000 for p in parts):raise ValueError('Incomplete Gem Fighter image')
    swapped=b''.join(parts);program=bytearray(len(swapped));program[::2]=swapped[1::2];program[1::2]=swapped[::2]
    # The original host initializes and advances its software Z80 through
    # ctx+32/+36 (file 2C670/2C790), independently of CPS coin-output bit 3.
    # On the board bus that bit holds a real Z80 in reset. Release that gate
    # during the original ready-byte wait; the real compiled Z80 must produce
    # 77 itself. Do not synthesize the handshake or skip its polling loop.
    rows=[line.split(maxsplit=2) for line in (work/'carte_image.txt').read_text().splitlines()]
    sites=[int(r[0],16) for r in rows if int(r[1],16)==0x36850]
    if len(sites)!=1:raise ValueError('Gem Fighter original reset-output map changed')
    gate=sites[0]
    if struct.unpack_from('>HHI',program,gate)!=(0x33FC,0x0F00,0x01804040):
        raise ValueError('Gem Fighter original sound-reset output changed')
    recovered_sha=hashlib.sha256(program).hexdigest()
    struct.pack_into('>H',program,gate+2,0x0F08)
    for name in ['carte_image.txt','chutes.json','ext_liste.txt','profile.json','native_hooks.json']:
        shutil.copy2(work/name,out/name)
    (out/'program.bin').write_bytes(program)
    entries={v[0] for v in struct.iter_unpack('>I',program[4:0x100]) if 0<v[0]<len(program) and not v[0]&1}
    (out/'entries.txt').write_text(''.join(f'{v:06x}\n' for v in sorted(entries)),encoding='utf-8')
    report=json.loads((out/'profile.json').read_text())
    report.update(program_sha256=hashlib.sha256(program).hexdigest(),program_bytes=len(program),assembly_unresolved=0,
        recovered_before_platform_binding_sha256=recovered_sha,
        sound_reset_binding=dict(original_source=0x36850,native=gate,original=0x0F00,board=0x0F08,
            original_host_callbacks=[0x2C670,0x2C790],handshake='Original compiled Z80 must write 77 to CFFF; polling preserved'))
    (ROOT/'evidence/gemfighter_program_recovery.json').write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8')
    (ROOT/'src/gemfighter_program.h').write_text('// Generated from the fingerprinted original Gem Fighter recovery.\n#pragma once\nnamespace alpha {\ninline constexpr char gemfighterProgramSHA[]="'+report['program_sha256']+'";\n}\n',encoding='utf-8')
    print(json.dumps({k:report[k] for k in ('program_sha256','program_bytes','assembly_unresolved','playable')},indent=2))


def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--work',type=Path,default=Path('/tmp/gemfighter-recovery'));p.add_argument('--analyze-only',action='store_true')
    a=p.parse_args();work=a.work.resolve();work.mkdir(parents=True,exist_ok=True)
    recovery,report=configure(work);print(json.dumps(report,indent=2),flush=True)
    if not a.analyze_only:sys.argv=['mame_test.py'];recovery.main();retain(work)


if __name__=='__main__':main()
