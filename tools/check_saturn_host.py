#!/usr/bin/env python3
"""Verify the restored native host and digital-controller boundaries."""
import argparse
import hashlib
import json
from pathlib import Path
import subprocess

ROOT=Path(__file__).resolve().parents[1]
REF=Path('/tmp/alpha-saturn-reference')
MAIN=Path('/tmp/alpha-saturn-native')
SOUND=Path('/tmp/alpha-saturn-sound')

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--only',choices=['host','controllers'])
    p.add_argument('--protocol-model-only',action='store_true',help='Verify controller packets without executing guest CPUs')
    a=p.parse_args()
    if a.only!='controllers':
        subprocess.run(['python3',str(ROOT/'tools/build_saturn_compositor.py')],check=True,capture_output=True)
    flags=['cc','-std=gnu11','-O2','-Wall','-Wextra','-Werror',*['-I'+str(p) for p in [REF/'include',ROOT/'src/saturn',
        ROOT/'third_party/SaturnRecomp/runner/include',ROOT/'third_party/SaturnRecomp/recompiler/include']]]
    if a.protocol_model_only and a.only!='controllers':p.error('Protocol-only mode requires --only controllers')
    objects=list(REF.glob('*.o')) if a.protocol_model_only else [*sorted((MAIN/'objects').glob('*.o')),*sorted((SOUND/'objects').glob('*.o')),
        *[p for p in REF.glob('*.o') if p.name not in {'sh2_interp.o','sh2_decoder.o','m68k.o'}]]
    for name in ['host','controllers']:
        if a.only and a.only!=name:continue
        sources=[ROOT/'tests'/('saturn_host_boundary.c' if name=='host' else 'saturn_controller_ports.c')]
        if name=='host':sources.extend(ROOT/'src/saturn'/p for p in ['runtime.c','canvas.c','canvas_raster.c'])
        if name=='host':sources.append(Path('/tmp/alpha-saturn-canvas/canvas_composite.o'))
        exe=MAIN/(name+'-boundary-check')
        command=flags+(['-DALPHA_SATURN_DIAGNOSTICS'] if name=='host' else [])+list(map(str,sources+objects))+['-Wl,--gc-sections',
            '-L'+str(ROOT/'build/tools'),'-lalpha_chd','-Wl,-rpath,'+str(ROOT/'build/tools'),'-lm','-o',str(exe)]
        compiled=subprocess.run(command,capture_output=True,text=True)
        if compiled.returncode:raise SystemExit(compiled.stdout+compiled.stderr)
        args=[str(exe)]
        if name=='host':args += [str(ROOT.parent/'upload/Street Fighter Zero 3 (Japan).chd'),str(ROOT/'cache/saturn/bios.bin')]
        result=subprocess.run(args,capture_output=True,text=True)
        stem='saturn_host_boundary' if name=='host' else 'saturn_controller_ports'
        (ROOT/'evidence'/(stem+'.log')).write_text(result.stdout+result.stderr)
        if result.returncode:raise SystemExit(result.stdout+result.stderr)
        report=json.loads(result.stdout.strip().splitlines()[-1])
        report.update(binary_sha256=hashlib.sha256(exe.read_bytes()).hexdigest(),
            frontend_linked=False,renderer_targets_verified=False,retail_two_player_match_verified=False)
        if a.protocol_model_only:report['guest_cpu_instructions_executed']=0
        report['scope']='Native host ownership, early firmware, stereo and backup access' if name=='host' else 'Primary-source digital-controller protocol truth tables'
        (ROOT/'evidence'/(stem+'.json')).write_text(json.dumps(report,indent=2)+'\n')
        print(json.dumps(report,indent=2))

if __name__=='__main__':main()
