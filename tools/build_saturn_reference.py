#!/usr/bin/env python3
"""Build the separate original-code interpreter oracle with direct CHD input."""
import argparse
import hashlib
import json
from pathlib import Path
import subprocess

ROOT = Path(__file__).resolve().parents[1]
SOURCE = ROOT / 'third_party/SaturnRecomp'
OUT = Path('/tmp/alpha-saturn-reference')


def sha(p):
    return hashlib.sha256(p.read_bytes()).hexdigest()


def viewport_oracle(text):
    """Apply the port's explicit layout policy after independent ISA semantics.

    This is opt-in developer instrumentation, never a CPU fallback. The same
    guarded presentation hooks run after each relevant original instruction;
    original fetch/decoder/cache/interrupt behavior remains in the oracle.
    """
    policies = [('saturn_viewport_culling.json', 'compare'),
                ('saturn_player_bounds.json', 'player'),
                ('saturn_meter_layout.json', 'meter')]
    rows = []
    for filename, method in policies:
        policy = json.loads((ROOT / 'reference' / filename).read_text())
        for site in policy['sites']:
            rows.append(f' case {site["pc"]}u: if(word=={site["word"]}u)'
                        f'alpha_saturn_viewport_{method}(c,pc,word);break;\n')
    dispatcher = '''
static int alpha_reference_viewport_enabled(void){
 static int enabled=-1;
 if(enabled<0)enabled=getenv("ALPHA_SATURN_REFERENCE_VIEWPORT")!=NULL;
 return enabled;
}
static inline void alpha_reference_viewport_after(sh2 *c,uint32_t pc,uint16_t word){
 if(!alpha_reference_viewport_enabled())return;
 switch(pc&0x07ffffffu){
''' + ''.join(rows) + ''' default:break;
 }
}
'''
    marker = '#define R       c->r\n'
    if text.count(marker) != 1:
        raise ValueError('Original oracle register anchor changed')
    text = '#include "viewport.h"\n' + text.replace(marker, marker + dispatcher)
    # Preserve the original independent executor and dispatch our hook only
    # after it succeeds, including its ordinary and delayed-slot call sites.
    marker = 'static int exec_one(sh2 *c, const sh2_insn *i)\n{'
    if text.count(marker) != 1:
        raise ValueError('Original oracle executor anchor changed')
    text = text.replace(marker, 'static int alpha_reference_exec_one(sh2 *c, const sh2_insn *i)\n{')
    marker = 'static int fast_movwtrace_on;'
    wrapper = '''static int exec_one(sh2 *c,const sh2_insn *i){
 int result=alpha_reference_exec_one(c,i);
 if(result)alpha_reference_viewport_after(c,i->addr,i->raw);
 return result;
}
'''
    if text.count(marker) != 1:
        raise ValueError('Original oracle wrapper anchor changed')
    text = text.replace(marker, wrapper + marker)
    marker = 'FAST_SIMPLE(op, pc, handled);'
    if text.count(marker) != 2:
        raise ValueError('Original oracle simple-executor anchors changed')
    text = text.replace(marker, marker + '\n    if(handled)alpha_reference_viewport_after(c,pc,op);')
    # The upstream NiGHTS recovery hack is inappropriate for a strict trace.
    marker = 'static void fault(sh2 *c, const char *why)\n{'
    if text.count(marker) != 1:
        raise ValueError('Original oracle fault anchor changed')
    text = text.replace(marker, marker + '''
    if(alpha_reference_viewport_enabled()){
        c->halted=1;c->fault=why;c->fault_pc=c->pc;return;
    }
''')
    return text


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--prepare-only', action='store_true',
                        help='Prepare the original platform sources and headers for a fresh Windows rebuild')
    args = parser.parse_args()
    OUT.mkdir(parents=True, exist_ok=True)
    include = OUT / 'include'
    include.mkdir(exist_ok=True)
    text = (SOURCE/'recompiler/include/disc.h').read_text()
    marker = '    /* One BIN per track is how most multi-track rips arrive'
    assert text.count(marker) == 1
    text = text.replace(marker, '    void *chd_context; /* direct development CHD reader */\n'+marker)
    (include/'disc.h').write_text(text)
    saturn_header = include/'saturn.h'
    text = (SOURCE/'runner/include/saturn.h').read_text()
    marker = '    uint8_t  wram_l[WRAM_L_SIZE];'
    if text.count(marker) != 1: raise ValueError('Saturn RAM anchor changed')
    text = text.replace(marker, '    uint8_t  alpha_dram4[0x400000]; /* 32-Mbit expansion cartridge */\n'+marker)
    saturn_header.write_text(text)
    bus = OUT/'bus.c'
    text = (SOURCE/'runner/src/bus.c').read_text()
    marker = 'static uint8_t *ram_ptr(saturn *s, uint32_t a, uint32_t size)\n{'
    if text.count(marker) != 1: raise ValueError('Saturn bus pointer anchor changed')
    text = text.replace(marker, marker+'\n    if (a >= 0x02400000u && a < 0x02800000u) {\n        uint32_t o=a-0x02400000u;\n        return size<=0x400000u-o ? s->alpha_dram4+o : NULL;\n    }')
    for mask, guard in [('0x07FFFFFFu','if (b==0x04FFFFFFu) return 0x5Cu;'),
                        ('0x07FFFFFEu','if (b==0x04FFFFFEu) return 0xFF5Cu;'),
                        ('0x07FFFFFCu','if (b==0x04FFFFFCu) return 0xFFFFFF5Cu;')]:
        # Only reads receive the ID result; write functions keep their original body.
        marker = f'    b = a & {mask};'
        index = text.index(marker)
        text = text[:index] + text[index:].replace(marker, marker+'\n    '+guard, 1)
    bus.write_text(text)
    interpreter = OUT/'sh2_interp.c'
    text = (SOURCE/'runner/src/sh2_interp.c').read_text()
    text = '#include "saturn_code_observer.h"\n#include "native_boot.h"\n'+text
    # The separate ISA oracle can enter through the same host system ABI as
    # the player. Its original instruction decoder/executor stays independent;
    # no oracle instruction implementation enters the shipping native path.
    reset_start=text.index('void sh2_reset(')
    reset_end=text.index('\n}\n',reset_start)
    text=text[:reset_end]+'\n    alpha_saturn_system_cpu_reset(c);'+text[reset_end:]
    # Service sentinels are host calls, not executable ROM. They must be
    # handled before the reference's instruction-address validation.
    anchor='    pc = c->pc;\n'
    if text.count(anchor)!=1:raise ValueError('Oracle system-service anchor changed')
    text=text.replace(anchor,anchor+'''    if(s->hle_active && (pc&0x07ffffffu)==0x00200000u && alpha_saturn_skip_movie(c))return 1;
    if(s->hle_active && (pc&0x07ff0000u)==ALPHA_SATURN_SYSTEM_BASE)return alpha_saturn_system_step(c);
''')
    anchor='        if (!ok) {\n'
    if text.count(anchor)!=1:raise ValueError('Oracle invalid-address anchor changed')
    text=text.replace(anchor,anchor+'''            if(alpha_reference_viewport_enabled()){
                fault(c,"address error on original reference fetch");return 0;
            }
''')
    for before,after in [
        ('                uint16_t op = ifetch(s, c, pc);',
         '                uint16_t op = ifetch(s, c, pc);\n                alpha_saturn_observe(c->is_slave,pc,op,c->cycles);'),
        ('    op = ifetch(s, c, pc);',
         '    op = ifetch(s, c, pc);\n    alpha_saturn_observe(c->is_slave,pc,op,c->cycles);'),
        ('\n            uint16_t sop = ifetch(s, c, pc + 2);',
         '\n            uint16_t sop = ifetch(s, c, pc + 2);\n            alpha_saturn_observe(c->is_slave,pc+2,sop,c->cycles);'),
        ('static __attribute__((noinline)) int fast_delay_slot(sh2 *c, uint16_t op, uint32_t pc)\n{',
         'static __attribute__((noinline)) int fast_delay_slot(sh2 *c, uint16_t op, uint32_t pc)\n{\n    alpha_saturn_observe(c->is_slave,pc,op,c->cycles);')]:
        if text.count(before)!=1:raise ValueError('Interpreter trace anchor changed')
        text=text.replace(before,after)
    text=text.replace('alpha_saturn_observe(c->is_slave,','alpha_saturn_observe(c,')
    text='#include "loading.h"\n'+text
    for call,pc,word in [('alpha_saturn_observe(c,pc,op,c->cycles);','pc','op'),
                         ('alpha_saturn_observe(c,pc+2,sop,c->cycles);','pc+2','sop')]:
        if not text.count(call):raise ValueError('Loading-screen observer boundary changed')
        hook=f'if((({pc})&0x07ffffffu)==0x0603621eu || (({pc})&0x07ffffffu)==0x06036584u)alpha_saturn_loading_screen(c,{pc},{word});\n'
        text=text.replace(call,hook+call)
    interpreter.write_text(viewport_oracle(text))
    sound_cpu=OUT/'m68k.c'
    text=(SOURCE/'runner/src/m68k.c').read_text()
    text='#include "saturn_sound_observer.h"\n'+text
    anchor='    op = fetch16(m);\n'
    if text.count(anchor)!=1:raise ValueError('Sound fetch observer anchor changed')
    text=text.replace(anchor,'    alpha_sound_observe(m);\n'+anchor)
    for anchor,extra in [
        ('    uint16_t v = m68k_r16(m, m->pc);\n','    alpha_sound_fetch_word(m,v,2);\n'),
        ('    uint32_t v = m68k_r32(m, m->pc);\n','    alpha_sound_fetch_word(m,v,4);\n'),
        ('        step(m);\n','        alpha_sound_fetch_end(m);\n')]:
        if text.count(anchor)!=1:raise ValueError('Sound operand observer anchor changed')
        text=text.replace(anchor,anchor+extra)
    anchor='    m->irq_vector = -1;\n'
    if text.count(anchor)!=1:raise ValueError('Sound reset observer anchor changed')
    text=text.replace(anchor,anchor+'    alpha_sound_observe_reset(m);\n')
    sound_cpu.write_text(text)
    smpc=OUT/'smpc.c'
    text=(SOURCE/'runner/src/smpc.c').read_text()
    text='#include "controller_ports.h"\n'+text
    before='''    ow(s, 1 + (int)report_len, 0xF0); /* port 2: direct, no device            */
    for (i = 2 + (int)report_len; i < 32; i++) ow(s, i, 0xFF);'''
    after='''    uint8_t second_lo,second_hi;
    int next=1+(int)report_len;
    if(alpha_saturn_pad2_get(s,&second_lo,&second_hi)){
        ow(s,next++,0xF1);ow(s,next++,0x02);
        ow(s,next++,(uint8_t)~second_lo);ow(s,next++,(uint8_t)(~second_hi|0x07u));
    }else ow(s,next++,0xF0);
    for(i=next;i<32;++i)ow(s,i,0xFF);'''
    if text.count(before)!=1:raise ValueError('Second-port INTBACK anchor changed')
    text=text.replace(before,after)
    before='    if (port != 0) return 0x00;          /* NullPeripheral::WritePDR */'
    if text.count(before)!=1:raise ValueError('Second-port direct I/O anchor changed')
    text=text.replace(before,'    if (port != 0 && !alpha_saturn_pad2_get(s,&lo,&hi)) return 0x00;')
    if text.count('if (s->pad1_analog)')!=2:raise ValueError('Digital/analog port anchor changed')
    text=text.replace('if (s->pad1_analog)','if (port == 0 && s->pad1_analog)')
    smpc.write_text(text)
    text = (SOURCE/'recompiler/src/disc.c').read_text()
    text = text.replace('#include "disc.h"', '#include "disc.h"\n#include "chd_disc.h"\n#include "translation.h"', 1)
    patches = [
        ('    memset(d, 0, sizeof(*d));\n\n    if (n > 4',
         '    memset(d, 0, sizeof(*d));\n    if (alpha_saturn_chd_probe(path)) return alpha_saturn_chd_open(d,path);\n\n    if (n > 4'),
        ('void disc_close(disc *d)\n{', 'void disc_close(disc *d)\n{\n    alpha_saturn_translation_detach(d);\n    if (d->chd_context) alpha_saturn_chd_close(d);'),
        ('const disc_track *disc_track_for_lba(const disc *d, uint32_t lba)\n{',
         'const disc_track *disc_track_for_lba(const disc *d, uint32_t lba)\n{\n    if (alpha_saturn_translation_active(d)) return alpha_saturn_translation_track(d,lba);\n    if (d->chd_context) return alpha_saturn_chd_track(d,lba);'),
        ('int disc_read_sector(disc *d, uint32_t lba, void *out2048, track_mode *out_mode)\n{',
         'int disc_read_sector(disc *d, uint32_t lba, void *out2048, track_mode *out_mode)\n{\n    if (alpha_saturn_translation_active(d)) return alpha_saturn_translation_read_sector(d,lba,out2048,out_mode);\n    if (d->chd_context) return alpha_saturn_chd_sector(d,lba,out2048,out_mode);'),
        ('int disc_read_raw(disc *d, uint32_t lba, void *out2352)\n{',
         'int alpha_saturn_disc_read_raw_original(disc *d, uint32_t lba, void *out2352)\n{\n    if (d->chd_context) return alpha_saturn_chd_raw(d,lba,out2352);')]
    for before, after in patches:
        if text.count(before) != 1: raise ValueError('Upstream patch anchor changed')
        text = text.replace(before, after)
    disc = OUT/'disc.c'
    disc.write_text(text)
    boot = OUT/'boot.c'
    text = (SOURCE/'runner/src/boot.c').read_text()
    text = text.replace('#include "../../external/sh2-recomp-core/common/sh2_isa.h"', '#include "sh2_isa.h"')
    boot.write_text(text)
    cdblock=OUT/'cdblock.c'
    text=(SOURCE/'runner/src/cdblock.c').read_text()
    text='#include "loading.h"\n'+text
    anchor='    switch (op) {\n'
    if text.count(anchor)!=1:raise ValueError('CD command boundary changed')
    text=text.replace(anchor,'    alpha_saturn_loading_command(s,op);\n'+anchor)
    anchor='        int quota = CD_SECTORS_PER_TICK;\n'
    if text.count(anchor)!=1:raise ValueError('CD data quota boundary changed')
    text=text.replace(anchor,'        unsigned native_quota=alpha_saturn_loading_quota(s);\n        int quota=native_quota?(int)native_quota:CD_SECTORS_PER_TICK;\n')
    anchor='        if (pace) {\n'
    if text.count(anchor)!=1:raise ValueError('CD data pacing boundary changed')
    text=text.replace(anchor,'        if (pace && !native_quota) {\n')
    anchor='    if (now - cd->last_peri_cy < interval) return;\n'
    if text.count(anchor)!=1:raise ValueError('CD report pacing boundary changed')
    text=text.replace(anchor,'    if (now - cd->last_peri_cy < alpha_saturn_loading_period(s,interval)) return;\n')
    cdblock.write_text(text)
    if args.prepare_only:
        print(json.dumps(dict(prepared_sources=True, compiled=False,
            output=str(OUT), files={str(p.relative_to(OUT)):sha(p)
                for p in [include/'disc.h',saturn_header,bus,boot,interpreter,
                          sound_cpu,smpc,disc,cdblock]}),indent=2))
        return
    sources = [SOURCE/'runner/src'/f'{name}.c' for name in
               ['scu_dsp','bios','vdp1','debugview','vdp2',
                'm68k_bus','scsp','scsp_dsp','sound','png']]
    sources += [bus, interpreter, sound_cpu, smpc, disc, cdblock, ROOT/'src/saturn/native_boot.c', ROOT/'src/saturn/native_save.c', ROOT/'src/saturn/loading.c', ROOT/'src/saturn/chd_disc.c', ROOT/'src/saturn/translation.c', ROOT/'src/saturn/controller_ports.c', ROOT/'src/saturn/viewport.c', SOURCE/'recompiler/src/game_config.c',
                SOURCE/'external/sh2-recomp-core/common/sh2_decoder.c']
    sources += [ROOT/'third_party/libchdr/deps/miniz-3.1.1/miniz.c']
    flags = ['cc','-std=gnu11','-O2','-D_FILE_OFFSET_BITS=64']
    flags += ['-I'+str(p) for p in [include, ROOT/'tools', ROOT/'src/saturn', SOURCE/'runner/include',
               SOURCE/'recompiler/include', SOURCE/'external/sh2-recomp-core/common',
               ROOT/'third_party/libchdr/include',ROOT/'cache/validation-sdk/include']]
    objects = []
    for p in sources:
        obj = OUT/(p.stem+'.o')
        fingerprint = hashlib.sha256((sha(p)+sha(include/'disc.h')+sha(saturn_header)+sha(ROOT/'tools/saturn_code_observer.h')+str(flags)).encode()).hexdigest()
        if p==sound_cpu:
            fingerprint=hashlib.sha256((fingerprint+sha(ROOT/'tools/saturn_sound_observer.h')).encode()).hexdigest()
        if p==ROOT/'src/saturn/viewport.c':
            fingerprint=hashlib.sha256((fingerprint+sha(ROOT/'src/saturn/viewport.h')+sha(ROOT/'src/saturn/hud_layout.h')+sha(ROOT/'src/saturn/viewport_sites.inc')+sha(ROOT/'src/saturn/player_bounds.inc')+sha(ROOT/'src/saturn/meter_layout.inc')).encode()).hexdigest()
        if p==ROOT/'src/saturn/loading.c' or p==cdblock:
            fingerprint=hashlib.sha256((fingerprint+sha(ROOT/'src/saturn/loading.h')+sha(ROOT/'src/saturn/loading_policy.inc')+sha(ROOT/'src/saturn/scene_policy.inc')).encode()).hexdigest()
        if p.name in ['native_boot.c','native_save.c']:
            fingerprint=hashlib.sha256((fingerprint+sha(ROOT/'src/saturn/native_boot.h')+sha(ROOT/'src/saturn/native_save.h')).encode()).hexdigest()
        if p.name=='translation.c':
            fingerprint=hashlib.sha256((fingerprint+sha(ROOT/'src/saturn/translation.h')+sha(ROOT/'src/saturn/translation_identity.h')).encode()).hexdigest()
        stamp = obj.with_suffix('.sha256')
        if not obj.exists() or not stamp.exists() or stamp.read_text()!=fingerprint:
            subprocess.run(flags+['-c',str(p),'-o',str(obj)],check=True)
            stamp.write_text(fingerprint)
        objects.append(obj)
    binaries=[]
    for name, main in [('saturn-inspect-chd',SOURCE/'recompiler/src/main.c'),
                       ('saturn-original',boot)]:
        exe=OUT/name
        subprocess.run(flags+['-include','unistd.h',str(main),*map(str,objects),'-L'+str(ROOT/'build/tools'),
                       '-lalpha_chd','-Wl,-rpath,'+str(ROOT/'build/tools'),'-l:libsodium.so.23','-lm','-o',str(exe)],check=True)
        binaries.append(dict(path=str(exe),sha256=sha(exe),bytes=exe.stat().st_size))
    report=dict(purpose='Separate interpreter development oracle only; not shipping game',
                binaries=binaries,overlay_files=[dict(path=str(p),sha256=sha(p))
                for p in [disc,include/'disc.h',saturn_header,bus,boot,interpreter,sound_cpu,smpc,cdblock]],main_cpu='SH2 interpreter',sound_cpu='MC68000 interpreter',
                cartridge=dict(bytes=0x400000,range='0x02400000..0x027fffff',id='0x5c',
                               reference='Ymir DRAM32MbitCartridge and SCU::ReadCartridge at 166a7fd117f3579a198e283cbcfb2f46df9d8a15'))
    (ROOT/'evidence/saturn_reference_build.json').write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps(report,indent=2))


if __name__=='__main__':main()
