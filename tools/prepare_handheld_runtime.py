#!/usr/bin/env python3
"""Recreate the portable Windows handheld runtime from fingerprinted retained files."""
import argparse
import hashlib
import json
import os
import re
from pathlib import Path
import shutil
import struct

ROOT=Path(__file__).resolve().parents[1]
CACHE=ROOT/'cache/handheld'

def sha(p):
    with p.open('rb') as f:return hashlib.file_digest(f,'sha256').hexdigest()

def pe_imports(p):
    b=p.read_bytes()
    if b[:2]!=b'MZ':raise ValueError('Expected Windows PE: '+str(p))
    pe=struct.unpack_from('<I',b,0x3c)[0]
    if b[pe:pe+6]!=b'PE\0\0d\x86':raise ValueError('Expected x64 PE: '+str(p))
    count=struct.unpack_from('<H',b,pe+6)[0];n=struct.unpack_from('<H',b,pe+20)[0];opt=pe+24
    if struct.unpack_from('<H',b,opt)[0]!=0x20b:raise ValueError('Expected PE32+')
    rva,size=struct.unpack_from('<II',b,opt+112+8);sections=[]
    for i in range(count):
        s=pe+24+n+i*40;vs,va,rs,raw=struct.unpack_from('<IIII',b,s+8);sections.append((va,max(vs,rs),raw))
    def offset(r):
        for va,size,raw in sections:
            if va<=r<va+size:return raw+r-va
        return r
    if not rva:return []
    pos=offset(rva);names=[]
    while any(b[pos:pos+20]):
        nr=struct.unpack_from('<I',b,pos+12)[0];start=offset(nr);names.append(b[start:b.index(0,start)].decode());pos+=20
    return names

def install(source,target):
    if target.exists() and sha(source)==sha(target):return
    target.parent.mkdir(parents=True,exist_ok=True)
    if target.exists():target.unlink()
    try:os.link(source,target)
    except OSError:shutil.copyfile(source,target)

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--import-windows',type=Path)
    p.add_argument('--import-cores',type=Path)
    p.add_argument('--import-gba',type=Path)
    p.add_argument('--import-gbc',type=Path)
    p.add_argument('--import-snes',type=Path)
    p.add_argument('--output',type=Path,default=ROOT/'build/runtime')
    a=p.parse_args();runtime=CACHE/'portable'
    if a.import_windows:
        if not a.import_cores:raise ValueError('Provide both official runtime and core source folders')
        available={q.name.lower():q for q in a.import_windows.glob('*.dll')}
        pending=[a.import_windows/'retroarch.exe',*sorted(a.import_cores.glob('*.dll'))];seen=set();system=set()
        while pending:
            q=pending.pop()
            if q in seen:continue
            seen.add(q)
            for name in pe_imports(q):
                if name.lower() in available:pending.append(available[name.lower()])
                else:system.add(name)
        for q in sorted(seen):
            target=runtime/('cores' if q.parent==a.import_cores else '')/q.name;install(q,target)
        for driver in ['xinput','sdl2']:
            for q in sorted((a.import_windows/'autoconfig'/driver).glob('*.cfg')):install(q,runtime/'autoconfig'/driver/q.name)
        for q in sorted((a.import_windows/'platforms').glob('*.dll')):
            pe_imports(q);install(q,runtime/'platforms'/q.name)
        (CACHE/'windows_system_dependencies.json').write_text(json.dumps(sorted(system),indent=2)+'\n')
    if not (runtime/'retroarch.exe').is_file():raise ValueError('Import the original portable runtime first')
    for q in CACHE.glob('*.png'):install(q,runtime/'overlays'/q.name)
    for q in CACHE.glob('*.info'):install(q,runtime/'overlays'/q.name)
    install(CACHE/'overlays-LICENSE',runtime/'licenses/overlays-MIT.txt')
    if a.import_windows:
        for name in ['Normal2x.filt','normal2x.dll']:
            install(a.import_windows/'filters/video'/name,runtime/'filters/video'/name)
    for q in (CACHE/'shaders').rglob('*'):
        if q.is_file():install(q,runtime/'shaders'/q.relative_to(CACHE/'shaders'))
    hotkeys=set(re.findall(r'std::string_view\{"([a-z_]+)"\}',(ROOT/'src/retroarch_hotkeys.h').read_text()))
    for q in (runtime/'autoconfig').rglob('*.cfg'):
        original=q.read_text();lines=[]
        for line in original.splitlines():
            key=line.split('=',1)[0].strip()
            if any(key=='input_'+name+suffix for name in hotkeys for suffix in ['', '_btn','_axis','_btn_label','_axis_label']):continue
            lines.append(line)
        text='\n'.join(lines)+'\n'
        if text!=original:q.write_text(text)
    locked='config_save_on_exit = false\nmenu_driver = "null"\ndesktop_menu_enable = false\nui_companion_enable = false\ninput_menu_toggle_gamepad_combo = 0\n'
    locked+=''.join(f'input_{key}{suffix} = "nul"\n' for key in sorted(hotkeys) for suffix in ['', '_btn','_axis'])
    for name in ['retroarch.cfg','retroarch.default.cfg']:
        q=runtime/name
        if not q.exists() or q.read_text()!=locked:q.write_text(locked)
    for key,source,expected,ext in [
        ('gba-alpha3',a.import_gba,'9b2170fc6b440a7c7f5bf2ad4103e5f97ff5bd0b07a1b50fda09d268f2623cec','gba'),
        ('gbc-alpha',a.import_gbc,'5393db89f3763c973438d8a6abd4ff83c404fe6cd58a8041adf2cd6d85535835','gbc'),
        ('snes-alpha2',a.import_snes,'910a29f834199c63c22beddc749baba746da9922196a553255deade59f4fc127','sfc')]:
        if source:
            if sha(source)!=expected:raise ValueError('Unexpected original handheld content: '+key)
            install(source,CACHE/'content'/key/('game.'+ext))
    members=[]
    for q in sorted(runtime.rglob('*')):
        if not q.is_file():continue
        members.append(dict(path=q.relative_to(runtime).as_posix(),bytes=q.stat().st_size,sha256=sha(q)))
        install(q,a.output/'handheld/retroarch'/q.relative_to(runtime))
    for q in sorted((CACHE/'content').rglob('*')):
        if q.is_file():install(q,a.output/q.relative_to(CACHE/'content'))
    report=dict(runtime='Official RetroArch Windows x64 1.22.2',files=members,total_bytes=sum(x['bytes'] for x in members),
        lcd_shader='Original public-domain LCD3x; nearest sampling',windows_runtime_verified=False,
        overlay_commit='50599bfa3f217920706c0fb833b36f706d507a23',shader_commit='a35069864b4bf30f8c8e740d57206543fb7e745e',
        scope='Runtime assets only; per-game launcher, actual render/save checks and Windows acceptance are separate')
    (ROOT/'evidence/handheld_runtime_assets.json').write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps(dict(files=len(members),bytes=report['total_bytes'],output=str(a.output.resolve())),indent=2))

if __name__=='__main__':main()
