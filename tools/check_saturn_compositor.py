#!/usr/bin/env python3
"""Verify original compositor identity and detect cross-context cache reuse."""
import hashlib
import json
from pathlib import Path
import subprocess

ROOT=Path(__file__).resolve().parents[1]
OUT=Path('/tmp/alpha-saturn-canvas')
REF=Path('/tmp/alpha-saturn-reference')

def main():
    subprocess.run(['python3',str(ROOT/'tools/build_saturn_compositor.py')],check=True,capture_output=True)
    includes=['-I'+str(p) for p in [REF/'include',ROOT/'src/saturn',ROOT/'third_party/SaturnRecomp/runner/include',ROOT/'third_party/SaturnRecomp/recompiler/include']]
    common=[str(ROOT/'tests/saturn_composite_identity.c'),*map(str,REF.glob('*.o')),
        '-L'+str(ROOT/'build/tools'),'-lalpha_chd','-Wl,-rpath,'+str(ROOT/'build/tools'),'-lm']
    flags=['cc','-std=gnu11','-O2','-Wall','-Wextra','-Werror',*includes]
    exe=OUT/'composite-identity'
    subprocess.run(flags+common+[str(OUT/'canvas_composite.o'),'-o',str(exe)],check=True)
    fixtures=sorted((ROOT/'cache/saturn/zero3/render_fixtures').glob('*.render.bin'))
    if not fixtures:raise SystemExit('The retained native render fixtures are required')
    reports=[]
    for fixture in fixtures:
        run=subprocess.run([str(exe),str(fixture)],check=True,capture_output=True,text=True)
        report=json.loads(run.stdout);report.update(fixture=fixture.name,fixture_sha256=hashlib.sha256(fixture.read_bytes()).hexdigest());reports.append(report)
    # A cache-isolation test must fail if its context key is removed.
    text=(OUT/'canvas_composite.c').read_text()
    if text.count('BG_HASH(owner_key);')!=1:raise SystemExit('Owner-key mutation anchor changed')
    mutant=OUT/'no-owner-composite.c';mutant.write_text(text.replace('BG_HASH(owner_key);','(void)owner_key;'))
    subprocess.run(['cc','-std=gnu11','-O2',*includes,'-c',str(mutant),'-o',str(mutant.with_suffix('.o'))],check=True)
    control=OUT/'no-owner-identity'
    subprocess.run(flags+common+[str(mutant.with_suffix('.o')),'-o',str(control)],check=True)
    result=subprocess.run([str(control),str(fixtures[-1])],capture_output=True,text=True)
    if not result.returncode or 'Second compositor context differs' not in result.stderr:
        raise SystemExit('The context-cache control did not detect the removed key')
    report=dict(passed=True,reports=reports,owner_key_removal_control_failed_as_expected=True,
        control_error=result.stderr.strip(),required_viewport_adaptation_verified=False,
        scope='Original source-frame pixels plus deliberately isolated cache/palette contexts, no guest CPU execution')
    (ROOT/'evidence/saturn_canvas_composite_identity.json').write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps(report,indent=2))

if __name__=='__main__':main()
