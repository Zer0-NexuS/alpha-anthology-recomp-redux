"""Build one private native diagnostic against the complete collection cache.

This produces a development runner, not a Windows player or release.
"""
import argparse
from pathlib import Path
import subprocess
import sys

ROOT=Path(__file__).resolve().parents[1]

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('source',type=Path,nargs='?')
    parser.add_argument('--frontend',action='store_true')
    parser.add_argument('--sodium-library',type=Path,default=Path('/lib/x86_64-linux-gnu/libsodium.so.23'))
    parser.add_argument('--jobs',type=int,default=4)
    parser.add_argument('--frontend-compiler',type=Path)
    args=parser.parse_args()
    if args.frontend:assert args.source is None
    else:
        assert args.source is not None
        source=args.source.resolve();assert source.is_file()and source.is_relative_to(ROOT/'tests')
    command=[sys.executable,str(ROOT/'tools/build_board_check.py'),'--app',
        '--generated','cache/aot/ro3','--sound-generated','cache/aot/ro3_sound',
        '--additional-generated','cache/aot/upper_linked','--additional-sound','cache/aot/upper_sound_linked']
    for key,main,sound in [('gold','gold','gold'),('alpha2','alpha2',None),
            ('zero2alpha','zero2alpha',None),('hyper','hyper','hyper'),
            ('alpha','alpha','alpha'),('gemfighter','gemfighter','gemfighter')]:
        command+=['--linked-game',key,'cache/aot/'+main+'_linked',
                  'cache/aot/'+sound+'_sound_linked'if sound else'-']
    command+=['--vendor','cache/validation-sdk',
        '--sdl-library','cache/validation-sdk/lib/libSDL3.so.0',
        '--sodium-library',str(args.sodium_library),
        '--work','build/collection_review_native','--jobs',str(args.jobs)]
    if not args.frontend:command+=['--test-source',str(source)]
    if args.frontend_compiler:command+=['--frontend-compiler',str(args.frontend_compiler)]
    # Regeneration and symbol binding must precede private builds as well as
    # Windows builds; an older linked directory can otherwise omit new hooks.
    subprocess.run([sys.executable,str(ROOT/'tools/generate_alpha_wide.py'),'--check'],cwd=ROOT,check=True)
    subprocess.run([sys.executable,str(ROOT/'tools/generate_alpha2_wide.py'),'--check'],cwd=ROOT,check=True)
    subprocess.run([sys.executable,str(ROOT/'tools/generate_zero2alpha_wide.py'),'--check'],cwd=ROOT,check=True)
    subprocess.run([sys.executable,str(ROOT/'tools/generate_gemfighter_native184.py'),'--check'],cwd=ROOT,check=True)
    subprocess.run([sys.executable,str(ROOT/'tools/generate_gemfighter_sound184.py'),'--check'],cwd=ROOT,check=True)
    subprocess.run([sys.executable,str(ROOT/'tools/repair_gold_condition_flags.py')],cwd=ROOT,check=True)
    # A fresh source restore intentionally omits these derived namespaces.
    # Recreate every required main/sound binding with checked source hashes.
    for name,main,sound in [('upper','ro5','ro5_sound'),('gold','ro6','ro6_sound'),
                           ('hyper','ro9','ro9_sound'),('alpha','alpha','alpha_sound'),
                           ('alpha2','alpha2',None),('zero2alpha','zero2alpha',None),
                           ('gemfighter','gemfighter','gemfighter_sound')]:
        for source,output in [(main,name+'_linked')]+([(sound,name+'_sound_linked')]if sound else[]):
            subprocess.run([sys.executable,str(ROOT/'tools/name_game_aot.py'),'--source',str(ROOT/'cache/aot'/source),'--output',str(ROOT/'cache/aot'/output),'--name',name],cwd=ROOT,check=True)
    subprocess.run([sys.executable,str(ROOT/'tools/verify_gold_input_bridge155.py')],cwd=ROOT,check=True)
    subprocess.run(command,cwd=ROOT,check=True)

if __name__=='__main__':main()
