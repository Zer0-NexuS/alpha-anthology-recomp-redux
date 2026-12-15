#!/usr/bin/env python3
"""Build the maintained Windows frontend from the master AOT cache."""
import argparse
from pathlib import Path
import subprocess
import sys
import shutil
from hyper_max_stage_entries import verify_native_stage_entries

ROOT = Path(__file__).resolve().parents[1]

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--compiler',required=True)
    p.add_argument('--work',type=Path,required=True)
    p.add_argument('--vendor',type=Path,default=ROOT/'third_party/RecompHostKit/vendor/windows')
    p.add_argument('--generated',type=Path,default=ROOT/'cache/aot/ro3')
    p.add_argument('--sound-generated',type=Path,default=ROOT/'cache/aot/ro3_sound')
    p.add_argument('--jobs',type=int,default=2)
    p.add_argument('--hyper-max-aot',type=Path,help='Generated HYPER MAX native code')
    p.add_argument('--collection-only',action='store_true',help='Reuse the unchanged MAX component for a collection-only fix')
    p.add_argument('--max-native-layout',action='store_true',help='Include the current native 512x224 MAX layout in the Windows build')
    a=p.parse_args()
    if a.hyper_max_aot:
        verify_native_stage_entries(a.hyper_max_aot)
    subprocess.run([sys.executable,str(ROOT/'tools/generate_ro3_native.py'),'--check'],check=True)
    for directory in (a.generated,a.sound_generated,a.vendor):
        if not directory.is_dir():raise ValueError('Missing build cache/SDK: '+str(directory))
    for tool in ('prepare_frontend_menu.py','prepare_frontend_fonts.py'):
        subprocess.run([sys.executable,str(ROOT/'tools'/tool)],check=True)
    upper=ROOT/'cache/aot/ro5';upper_sound=ROOT/'cache/aot/ro5_sound'
    linked=ROOT/'cache/aot/upper_linked';linked_sound=ROOT/'cache/aot/upper_sound_linked'
    for source,output in [(upper,linked),(upper_sound,linked_sound)]:
        subprocess.run([sys.executable,str(ROOT/'tools/name_game_aot.py'),'--source',str(source),'--output',str(output),'--name','upper'],check=True)
    gold=ROOT/'cache/aot/gold_linked';gold_sound=ROOT/'cache/aot/gold_sound_linked'
    subprocess.run([sys.executable,str(ROOT/'tools/repair_gold_condition_flags.py')],check=True)
    for source,output in [(ROOT/'cache/aot/ro6',gold),(ROOT/'cache/aot/ro6_sound',gold_sound)]:
        subprocess.run([sys.executable,str(ROOT/'tools/name_game_aot.py'),'--source',str(source),'--output',str(output),'--name','gold'],check=True)
    subprocess.run([sys.executable,str(ROOT/'tools/verify_gold_input_bridge155.py')],check=True)
    cmd=[sys.executable,str(ROOT/'tools/build_board_check.py'),'--app','--compiler',a.compiler,
         '--vendor',str(a.vendor),'--sdl-library',str(a.vendor/'lib/libSDL3.dll.a'),
         '--sodium-library',str(a.vendor/'lib/libsodium.a'),'--generated',str(a.generated),
         '--sound-generated',str(a.sound_generated),'--additional-generated',str(linked),'--additional-sound',str(linked_sound),'--work',str(a.work),'--jobs',str(a.jobs)]
    cmd+=['--linked-game','gold',str(gold),str(gold_sound)]
    hyper=ROOT/'cache/aot/hyper_linked';hyper_sound=ROOT/'cache/aot/hyper_sound_linked'
    for source,output in [(ROOT/'cache/aot/ro9',hyper),(ROOT/'cache/aot/ro9_sound',hyper_sound)]:
        subprocess.run([sys.executable,str(ROOT/'tools/name_game_aot.py'),'--source',str(source),'--output',str(output),'--name','hyper'],check=True)
    cmd+=['--linked-game','hyper',str(hyper),str(hyper_sound)]
    if a.hyper_max_aot:
        linked_hyper_max=ROOT/'cache/aot/hyper_max_linked'
        subprocess.run([sys.executable,str(ROOT/'tools/name_game_aot.py'),'--source',str(a.hyper_max_aot),
                        '--output',str(linked_hyper_max),'--name','hyper_max'],check=True)
        cmd+=['--linked-game','hyper_max',str(linked_hyper_max),'-']

    alpha=ROOT/'cache/aot/alpha_linked';alpha_sound=ROOT/'cache/aot/alpha_sound_linked'
    subprocess.run([sys.executable,str(ROOT/'tools/generate_alpha_wide.py'),'--check'],check=True)
    subprocess.run([sys.executable,str(ROOT/'tools/generate_alpha_sound.py'),'--check'],check=True)
    for source,output in [(ROOT/'cache/aot/alpha',alpha),(ROOT/'cache/aot/alpha_sound',alpha_sound)]:
        subprocess.run([sys.executable,str(ROOT/'tools/name_game_aot.py'),'--source',str(source),'--output',str(output),'--name','alpha'],check=True)
    cmd+=['--linked-game','alpha',str(alpha),str(alpha_sound)]
    alpha2=ROOT/'cache/aot/alpha2_linked'
    subprocess.run([sys.executable,str(ROOT/'tools/generate_alpha2_wide.py'),'--check'],check=True)
    subprocess.run([sys.executable,str(ROOT/'tools/name_game_aot.py'),'--source',str(ROOT/'cache/aot/alpha2'),'--output',str(alpha2),'--name','alpha2'],check=True)
    # e250 is byte-identical to Gold's retained program, so share its compiled
    # sound code while retaining Alpha 2's independent sample and game state.
    cmd+=['--linked-game','alpha2',str(alpha2),'-']
    zero2alpha=ROOT/'cache/aot/zero2alpha_linked'
    subprocess.run([sys.executable,str(ROOT/'tools/generate_zero2alpha_wide.py'),'--check'],check=True)
    subprocess.run([sys.executable,str(ROOT/'tools/name_game_aot.py'),'--source',str(ROOT/'cache/aot/zero2alpha'),'--output',str(zero2alpha),'--name','zero2alpha'],check=True)
    cmd+=['--linked-game','zero2alpha',str(zero2alpha),'-']
    gem=ROOT/'cache/aot/gemfighter_linked';gem_sound=ROOT/'cache/aot/gemfighter_sound_linked'
    subprocess.run([sys.executable,str(ROOT/'tools/generate_gemfighter_sound184.py'),'--check'],check=True)
    for source,output in [(ROOT/'cache/aot/gemfighter',gem),(ROOT/'cache/aot/gemfighter_sound',gem_sound)]:
        subprocess.run([sys.executable,str(ROOT/'tools/name_game_aot.py'),'--source',str(source),'--output',str(output),'--name','gemfighter'],check=True)
    cmd+=['--linked-game','gemfighter',str(gem),str(gem_sound)]
    subprocess.run(cmd,check=True)
    if a.collection_only:
        print('Windows collection binary built; existing MAX component is unchanged.')
        return
    subprocess.run([sys.executable,str(ROOT/'tools/build_psp_runtime.py'),'--gpu-only',
        '--compiler',a.compiler.replace('clang++','clang'),
        '--archiver',str(Path(a.compiler).parent/'llvm-ar'),
        '--work',str(ROOT/'build/psp_windows_sdk'),'--jobs',str(a.jobs)],check=True)
    subprocess.run([sys.executable,str(ROOT/'tools/build_max.py'),'--desktop','--windows',
        '--compiler',a.compiler.replace('clang++','clang'),'--runtime',str(ROOT/'build/psp_windows_sdk/libpsprecomp.a'),
        '--work',str(ROOT/'build/max_windows'),'--vendor',str(a.vendor),
        '--sdl-library',str(a.vendor/'lib/libSDL3.dll.a'),'--sodium-library',str(a.vendor/'lib/libsodium.a'),
        '--jobs',str(a.jobs),*(['--native-layout'] if a.max_native_layout else [])],check=True)
    shutil.copyfile(ROOT/'build/max_windows/AlphaMax.exe',a.work/'AlphaMax.exe')
    print('Windows game binary built; runtime/hardware validation is a separate gate.')

if __name__=='__main__':main()
