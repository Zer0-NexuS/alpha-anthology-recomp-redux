"""Replay fresh ordinary two-player roster starts and Gem's native sound range.

Run only after observing successful completion of the matching maintained
builder. This private software diagnostic does not establish Windows runtime.
"""
import argparse
import hashlib
import json
from pathlib import Path
import shutil
import subprocess
import struct
import sys
from build_cache_guard import verify_link
from verified_module import load_module

ROOT=Path(__file__).resolve().parents[1]

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--output',type=Path,required=True)
    parser.add_argument('--builder-log',type=Path,required=True)
    args=parser.parse_args()
    out=args.output.resolve();out.mkdir(parents=True,exist_ok=False)
    exe=ROOT/'build/collection_review_native/gemfighter_default_roster184'
    receipt=verify_link(exe)
    program=ROOT/'build/runtime/gemfighter/program.bin'
    original_program=ROOT/'cache/anthology/recovered_ro7/program.bin'
    source_sha='b57c3bfbec052d50aacfa6d21953b5f414ed01c713da16a92965d31f76e32255'
    assert program.read_bytes()==original_program.read_bytes()
    assert hashlib.sha256(program.read_bytes()).hexdigest()==source_sha
    sound_sha='5eb6a4d1246394574237e4328221a4e6ffdc7c4e75aa4e8d037ef3ac017ddfe4'
    assert hashlib.sha256((program.parent/'sound_program.bin').read_bytes()).hexdigest()==sound_sha
    module_path,module=load_module(536)
    module_sha='4948432b449ebc01244a59a5ff3f443577426577a5f4baacd4cc86ba8f90b984'
    assert hashlib.sha256(module).hexdigest()==module_sha
    dispatch=list(struct.unpack_from('<9I',module,0x42ed80-0x1f0000))
    assert dispatch==[0x2b36c0,0x2b3be0,0x2b5780,0x2b68f0,0x2b8510,0x2b8d90,0x2b9bc0,0,0x2b3c50]
    shutil.copyfile(exe.with_suffix('.build.json'),out/'Link_Receipt.json')
    shutil.copyfile(args.builder_log,out/'Builder.log')
    shutil.copyfile(ROOT/'tests/gemfighter_default_roster184.cpp',out/'Test_Source.cpp')
    shutil.copyfile(ROOT/'reference/gemfighter_sound_aot184.json',out/'Sound_Generation_Receipt.json')
    command=[str(exe),str(ROOT),str(out)]
    with(out/'Runtime.log').open('w')as log:
        result=subprocess.run(command,cwd=ROOT,stdout=log,stderr=subprocess.STDOUT)
    text=(out/'Runtime.log').read_text()
    pictures=sorted(out.glob('*.ppm'));headers=sorted(out.glob('*_ActorHeaders.bin'))
    passed=(result.returncode==0 and text.count('GEM_DEFAULT_ROSTER_CHARACTER ')==12
            and 'GEM_NATIVE_SOUND_RANGE_SWEEP_PASS raw_IDs=2208 'in text
            and 'GEM_DEFAULT_ROSTER_RUNTIME_PASS cells=12 players=2 fresh_runs=12 'in text
            and len(pictures)==24 and len(headers)==12)
    assert verify_link(exe)['artifact_sha256']==receipt['artifact_sha256']
    proof={'runtime_passed':passed,'runtime_exit':result.returncode,'command':command,
           'current_link_verified_before_and_after_run':True,
           'artifact_bytes':exe.stat().st_size,'artifact_sha256':receipt['artifact_sha256'],
           'fresh_runs':12,'players':2,'RAM_cursor_assists':False,'snapshots':False,
           'cheat_sequences':False,'native_sound_choices':2208,
           'sound_scope':'Native command and source-driver coverage; full-duration song playback not claimed',
           'actual_pictures_require_visual_review':True,'Windows_runtime':False,
           'unchanged_recovered_program_sha256':source_sha,
           'unchanged_runtime_sound_program_sha256':sound_sha,
           'original_round_health_gate':{'source_module_sha256':module_sha,'dispatch_table':'42ED80',
                 'dispatch_targets':dispatch,'prefight_submode':4,'prefight_handler':'2B5780',
                 'active_submode':6,'active_handler':'2B68F0','recovered_advance_submode':'019F6A',
                 'recovered_health_fill':'01A07C..01A0B4','full_health':0x90},
           'pictures':{p.name:hashlib.sha256(p.read_bytes()).hexdigest()for p in pictures},
           'actor_headers':{p.name:hashlib.sha256(p.read_bytes()).hexdigest()for p in headers}}
    (out/'Verification.json').write_text(json.dumps(proof,indent=2)+'\n')
    print(text[-10000:]);sys.exit(0 if passed else result.returncode or 1)

if __name__=='__main__':main()
