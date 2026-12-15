#!/usr/bin/env python3
"""Build the Saturn desktop host against the retained strict native CPU objects."""
import argparse
import hashlib
import json
from pathlib import Path
import subprocess

ROOT=Path(__file__).resolve().parents[1]
REF=Path('/tmp/alpha-saturn-reference')
MAIN=Path('/tmp/alpha-saturn-native')
SOUND=Path('/tmp/alpha-saturn-sound')

def sha(path):return hashlib.sha256(path.read_bytes()).hexdigest()

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--work',type=Path,default=ROOT/'build/saturn_linux')
    a=p.parse_args();a.work.mkdir(parents=True,exist_ok=True)
    sdk=ROOT/'cache/validation-sdk';hostkit=ROOT/'third_party/RecompHostKit'
    includes=['-I'+str(d) for d in [REF/'include',ROOT/'src/saturn',ROOT/'third_party/SaturnRecomp/runner/include',ROOT/'third_party/SaturnRecomp/recompiler/include',sdk/'include',hostkit/'include']]
    objects=[]
    for source in [ROOT/'src/saturn'/n for n in ['runtime.c','canvas.c','canvas_raster.c']]:
        obj=a.work/(source.stem+'.o')
        subprocess.run(['cc','-std=gnu11','-O2','-ffunction-sections','-fdata-sections',*includes,'-c',str(source),'-o',str(obj)],check=True);objects.append(obj)
    objects += [Path('/tmp/alpha-saturn-canvas/canvas_composite.o'),*sorted((MAIN/'objects').glob('*.o')),*sorted((SOUND/'objects').glob('*.o')),
        *[f for f in REF.glob('*.o') if f.name not in {'bios.o','sh2_interp.o','sh2_decoder.o','m68k.o'}]]
    sources=[ROOT/'src/saturn_desktop.cpp',ROOT/'src/saturn/session.cpp',ROOT/'src/saturn/backup_store.cpp',ROOT/'src/presentation_options.cpp',
        *[hostkit/'src'/n for n in ['menu.cpp','input.cpp','overlay_sdl.cpp']]]
    exe=a.work/'AlphaSaturn'
    subprocess.run(['c++','-std=c++20','-O2','-pthread',*includes,*map(str,sources+objects),'-Wl,--gc-sections',
        '-L'+str(ROOT/'build/tools'),'-lalpha_chd','-Wl,-rpath,'+str(ROOT/'build/tools'),
        '-L'+str(sdk/'lib'),'-l:libSDL3.so.0','-Wl,-rpath,'+str(sdk/'lib'),'-l:libsodium.so.23','-lm','-o',str(exe)],check=True)
    symbols=subprocess.check_output(['nm',str(exe)],text=True).split()
    forbidden=['bios_rom_load','bios_reset_vector','bios_hle_install','bios_hle_call','sh2_decode','sh2_step_impl','decode_cached','alpha_sound_semantics','_ZL4stepP4m68k']
    if any(s in symbols for s in forbidden):raise RuntimeError('Generic guest CPU execution linked into desktop')
    report=dict(binary=str(exe),bytes=exe.stat().st_size,sha256=sha(exe),strict_native_cpus=True,
        generic_cpu_decoder_absent=True,firmware_required=False,firmware_loader_absent=True,windows_verified=False,retail_validation_complete=False)
    (ROOT/'evidence/saturn_desktop_build.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))

if __name__=='__main__':main()
