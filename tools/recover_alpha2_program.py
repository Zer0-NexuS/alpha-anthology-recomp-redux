#!/usr/bin/env python3
"""Recover the USA Alpha 2 module using the established Anthology toolchain."""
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
BASE,START=0x1F0000,0x235A0
PROFILES={
    'alpha2':dict(module=543,name='ro8',header=(0x336F574D,9,BASE,0x2EB8C0,0x299400,0xA80,0x774D00),
        loader=0x13B7C,entry=0x2154B0,reset=0x37580,frame=0x43560,init=0x433C0,irq=0x438C0,
        save=(0x44560,0x44790),inputs=(0x2BE268,0x2BE28C),action_root=0x6A266C,action_count=24,
        action_dispatch=0x1EB0CC,action_store=0x1EB1C8,
        action_sha='047a7174f1d89c0eb924bc4983971e2f130f558448bc7a03e20e8d5287a094d8'),
    'zero2alpha':dict(module=348,name='ro4',header=(0x336F574D,5,BASE,0x3084C0,0x284980,0xA80,0x77CE80),
        loader=0x138AC,entry=0x2152C0,reset=0x2AB90,frame=0x366F0,init=0x36550,irq=0x36A50,
        save=(0x376F0,0x37920),inputs=(0xEEFE8,0xEF00C),action_root=0x6DB2B0,action_count=32,
        action_dispatch=0x19BC4C,action_store=0x19BD48,
        action_sha='aac6f1f53c5f88fb645a1b433ec183c78103a2c4ef304d558b1726be4ed48784'),
}

def configure(work,game='alpha2'):
    config=PROFILES[game];HEADER=config['header']
    source,buf=load_module(config['module'])
    if struct.unpack_from('<7I',buf)!=HEADER:raise ValueError('USA Alpha 2 layout changed')
    _,menu=load_module(203);row=struct.unpack_from('<45I',menu,config['loader'])
    if (row[3],row[4],row[-1])!=(config['module'],0x864000,config['entry']):raise ValueError('USA Alpha 2 loader changed')
    os.environ.update(MODULE='ro3',MEMMODE='cps2',EXTRACT_MODULES=str(source.parent),TRAVAIL=str(work),ANIM_CACHE=str(work/'anims'))
    sys.path.insert(0,str(UPSTREAM))
    import mips
    original_decode=mips.decode
    normalized={};aliases={}
    for x in original_decode(buf,START,HEADER[3]):
        if x.m!='lw' or x.imm!=0x2790:continue
        before,load,offset,add,access=list(original_decode(buf,x.va-4,x.va+16))
        if not (before.m=='lui' and before.rt==load.rs and before.imm==0x1A
                and offset.m=='ori' and offset.rs==0 and offset.rt==1 and 0xC000<=offset.imm<0xD000
                and add.m=='addu' and {add.rs,add.rt}=={load.rt,1}
                and access.m in ('lb','sb') and access.rs==add.rd and access.simm==0):
            raise ValueError(f'Alpha 2 sound-pointer protocol changed: {x.va:x}')
        physical=0x860001+2*(offset.imm-0xC000)
        normalized[load.va]=(0xF<<26)|(load.rt<<16)|0x86
        normalized[add.va]=(0xF<<26)|(add.rd<<16)|(physical>>16)
        normalized[access.va]=(access.w&0xFFFF0000)|(physical&65535)
        aliases[f'{access.va:06x}']=dict(z80=offset.imm,ps2_bus=physical,native_bus=0x618001+2*(offset.imm-0xC000))
    if not aliases:raise ValueError('Alpha 2 sound-pointer inventory is empty')
    def decode(data,start=0,end=None):
        if data[:28]==buf[:28] and end is not None and end-start>0x4000:start=max(start,START)
        for x in original_decode(data,start,end):
            yield mips.Ins(x.va,normalized[x.va]) if data[:28]==buf[:28] and x.va in normalized else x
    mips.CODE0=START;mips.decode=decode
    audit={}
    adapted_module('extra_regs',[('0x22de0 if end == 0x3bf140 else 0x22b00','0x235A0',2)],audit)
    translate=adapted_module('translate',[
        ('0x22de0 if end==0x3bf140 else 0x22b00','0x235A0',1),
        ('0x22de0 if _e==0x3bf140 else 0x22b00','0x235A0',1),
        ('return PORT_RAM + 0x80000 + (rel - 0x50000)','return PORT_RAM + 0x100000 + (rel - 0x50000)',1),
        ("            if nm and nm[0]=='A' and m=='sw':\n",
         """            if ins.va in ALPHA2_MASK24_STORES:
                if nm!=('A',0) or m!='sw' or not DPTR_FIX.get(0):
                    raise ValueError('Alpha 2 packed animation-pointer destination changed')
                out.append((ins.va,'Alpha 2 packed animation pointer: mask 24 bits; JSR CONV_A0',
                    [0x40e7,0x2f08,0x0297,0x00ff,0xffff,0x205f,0x44df,0x4eb8,DPTR_FIX[0]]))
                for r,sy in list(st.items()):
                    if sy and sy.kind=='an' and sy.val[0]==0:st[r]=None
                REG68[nm]=None;i+=1;continue
            if nm and nm[0]=='A' and m=='sw':
""",1),
    ],audit)
    mask=struct.pack('<6I',0x3C027000,0x8C421100,0x00021A3C,0x00031A3E,0x3C027000,0xAC431100)
    masks=[at+20 for at in range(START,HEADER[3]-len(mask)+1,4) if buf[at:at+len(mask)]==mask]
    translate.ALPHA2_MASK24_STORES=set(masks)
    translate._RAM_CACHE[bytes(buf[:32])]=0x80;translate.PORT_RAM=0xE00000
    # The player action dispatcher reads this root and then a per-character
    # code table. Those secondary tables also have direct readers. The
    # upstream endian optimization sees only the direct readers and wrongly
    # turns their shared storage into big-endian longs. Preserve the original
    # halfword order for these tables so both readers receive the same pointer.
    action_start=config['action_root']-BASE
    action_bytes=buf[action_start:action_start+4*config['action_count']]
    action_tables=struct.unpack('<%dI'%config['action_count'],action_bytes)
    if hashlib.sha256(action_bytes).hexdigest()!=config['action_sha'] or struct.unpack_from('<I',buf,config['action_store'])[0]!=0xAC431100:
        raise ValueError('Alpha 2 family indirect action table fingerprint changed')
    assembler=adapted_module('assemble',[
        ('unresolved+=1',"unresolved+=1; print('ALPHA2_UNRESOLVED',hex(it.va),it.kind,it.mn,'target',it.tgt,flush=True)",10),
        ('    exclues=set()',
         '    exclues={p for p,end in ext if any(p<=root<end for root in ALPHA2_INDIRECT_TABLES)}',1),
    ],audit)
    assembler.ALPHA2_INDIRECT_TABLES=set(action_tables)
    import profils
    _,upper=load_module(350)
    helpers={0x235A0:'movem_push',0x23900:'movem_pop',0x23C60:'andi_ccr',0x23CE0:'sbcd',0x23E30:'abcd'}
    reference=dict(movem_push=0x22B00,movem_pop=0x22E60,andi_ccr=0x231C0,sbcd=0x23350,abcd=0x234A0)
    def body(data,at):
        result=[]
        for x in original_decode(data,at,at+0x1000):
            result.append(x.w&0xFC000000 if x.op in (2,3) else x.w&0xFFFF0000 if x.op==15 else x.w)
            if x.m=='jr' and x.rs==31:
                result.append(struct.unpack_from('<I',data,x.va+4)[0]);return result
        raise ValueError('Unterminated compiler helper')
    for at,name in helpers.items():
        if body(buf,at)!=body(upper,reference[name]):raise ValueError('Alpha 2 compiler helper differs: '+name)
    # Original source fingerprints: frame clear, task table, current task and
    # save/restore routines matched against Gold's complete original helpers.
    checks={config['frame']+0x28:0xA0608240,config['frame']+0x34:0x24638038,config['frame']+0x24C:0xAC64823C,config['irq']+0x1B4:0xA0438240}
    for at,word in checks.items():
        if struct.unpack_from('<I',buf,at)[0]!=word:raise ValueError('Alpha 2 scheduler fingerprint changed')
    sites=config['inputs']
    for at in sites:
        a,b,c=struct.unpack_from('<3I',buf,at-8)
        if (a,b,c)!=(0x3C020021,0x24424540,0x0040F809):raise ValueError('Alpha 2 input callback fingerprint changed')
    profils.P=dict(fichier=source.name,va_reset=config['reset'],va_frame=config['frame'],va_init=config['init'],
        irq2=config['irq'],sauve_regs=config['save'],hooks=str(work/'native_hooks.json'),
        manette={sites[0]:(1,0x58,0x49A),sites[1]:(2,0x5C,0x89A)},
        aides={BASE+k:v for k,v in helpers.items()},be48=0,musique=None,objets_intro=None,
        palettes=None,mains=False,travail=str(work),sortie='roms_'+config['name'])
    profils.NOM=config['name']
    kernel=adapted_module('kernel68k',[("a.L('boucle')\n    a.emit(0x3c39)",
        "a.L('boucle')\n    a.emit(0x422d,0x8241)  # original frame-entry work-inhibit clear\n    a.emit(0x3c39)",1)],audit)
    kernel.TCB=0x8038;kernel.CURTCB=0x823C
    import assets_natifs as assets
    assets.N_SITE=assets.N_PERSO=assets.N_FIN=0
    assets.NATIF_SITE=assets.NATIF_PERSO=assets.T_FIN=None
    assets.FIXES={};assets.SITES={};assets.SITES_DYN={};assets.PERSO_JOUEUR={}
    import census
    census.RO3=str(source);os.environ['MODULE']=config['name']
    recovery=adapted_module('mame_test',[
        ('PR + 0x80000','PR + 0x100000',2),
        ('R1 = recopie(0x61F3F0, 0xe188, 256, 0x200, True)',"R1 = recopie(0x61F3F0, 0xe188, 256, 0x200, True) if P['mains'] else []",1),
        ('R2 = recopie(0x63A9F0, 0xed88, 64, 0x80, False)',"R2 = recopie(0x63A9F0, 0xed88, 64, 0x80, False) if P['mains'] else []",1),
    ],audit)
    targets=sorted({x.tgt-BASE for x in decode(buf,START,HEADER[3]) if x.m=='jal'})
    native=[t for t in targets if START<=t<HEADER[3] and recovery.native_at(buf,t)]
    hooks={f'{t:x}':dict(type='original native module service',sites=[]) for t in native}
    for x in decode(buf,START,HEADER[3]):
        if x.m=='jal' and f'{x.tgt-BASE:x}' in hooks:hooks[f'{x.tgt-BASE:x}']['sites'].append(f'{x.va:x}')
    (work/'native_hooks.json').write_text(json.dumps(hooks,indent=2)+'\n')
    original_assemble=recovery.assemble
    def assemble(*args,**kwargs):
        items,words,unresolved=original_assemble(*args,**kwargs)
        if unresolved:raise ValueError(f'Alpha 2 has {unresolved} unresolved assembly targets')
        return items,words,unresolved
    recovery.assemble=assemble
    report=dict(game=game,module=config['module'],source_sha256=hashlib.sha256(buf).hexdigest(),header=list(HEADER),
        ram_base=0x800000,loader_record=config['loader'],main_ranges=[[START,HEADER[3]]],
        excluded_sound_range=[0x80,START],sound_pointer_aliases=aliases,packed_pointer_masks=masks,
        helpers_verified=5,adapters=audit,native_services=native,
        shared_action_root=config['action_root'],shared_action_tables=list(action_tables),action_dispatch=config['action_dispatch'],
        private_state_regions=[dict(source=[HEADER[6],0x800000],native=[0xE00000,0xE00000+0x800000-HEADER[6]]),
                               dict(source=[0x850000,0x880000],native=[0xF00000,0xF30000])],
        task_table_displacement=0x8038,current_task_displacement=0x823C,
        playable=False,scope=f'Original {game} recovery only; native execution and content remain unverified')
    (work/'profile.json').write_text(json.dumps(report,indent=2)+'\n')
    return recovery,report

def retain(work,game='alpha2'):
    config=PROFILES[game]
    out=ROOT/('cache/anthology/recovered_'+config['name']);out.mkdir(parents=True,exist_ok=True)
    names=['sz3ud.03c','sz3ud.04c','sz3.05c','sz3.06c','sz3.07c','sz3.08c','sz3.09c','sz3.10b']
    parts=[(work/('roms_'+config['name'])/'sfa3ud'/n).read_bytes() for n in names]
    if any(len(p)!=0x80000 for p in parts):raise ValueError('Incomplete Alpha 2 recovered image')
    swapped=b''.join(parts);program=bytearray(len(swapped));program[::2]=swapped[1::2];program[1::2]=swapped[::2]
    for name in ['carte_image.txt','chutes.json','ext_liste.txt','profile.json','native_hooks.json']:shutil.copy2(work/name,out/name)
    (out/'program.bin').write_bytes(program)
    entries={v[0] for v in struct.iter_unpack('>I',program[4:0x100]) if 0<v[0]<len(program) and not v[0]&1}
    (out/'entries.txt').write_text(''.join(f'{v:06x}\n' for v in sorted(entries)))
    report=json.loads((out/'profile.json').read_text());report.update(program_sha256=hashlib.sha256(program).hexdigest(),program_bytes=len(program),assembly_unresolved=0,scope=f'Original {game} recovery only; native execution and content remain unverified')
    (ROOT/f'evidence/{game}_program_recovery.json').write_text(json.dumps(report,indent=2)+'\n')
    (ROOT/f'src/{game}_program.h').write_text('// Generated from the fingerprinted original '+game+' recovery.\n#pragma once\nnamespace alpha {\ninline constexpr char '+game+'ProgramSHA[]="'+report['program_sha256']+'";\n}\n')
    print(json.dumps({k:report[k] for k in ['program_sha256','program_bytes','assembly_unresolved','playable']},indent=2))

def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--game',choices=PROFILES,default='alpha2');p.add_argument('--work',type=Path);p.add_argument('--analyze-only',action='store_true');a=p.parse_args();work=(a.work or Path('/tmp')/(a.game+'-recovery')).resolve();work.mkdir(parents=True,exist_ok=True)
    recovery,report=configure(work,a.game);print(json.dumps(report,indent=2),flush=True)
    if not a.analyze_only:sys.argv=['mame_test.py'];recovery.main();retain(work,a.game)

if __name__=='__main__':main()
