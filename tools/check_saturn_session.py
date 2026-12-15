#!/usr/bin/env python3
"""Check the worker boundary, pause acknowledgement and both host canvas modes."""
import json
from pathlib import Path
import subprocess
import tempfile
from build_saturn_desktop import ROOT,REF,MAIN,SOUND
def main():
    work=ROOT/'build/saturn_linux';exe=work/'session-check'
    objects=[*[work/(n+'.o') for n in ['runtime','canvas','canvas_raster']],Path('/tmp/alpha-saturn-canvas/canvas_composite.o'),
        *sorted((MAIN/'objects').glob('*.o')),*sorted((SOUND/'objects').glob('*.o')),
        *[p for p in REF.glob('*.o') if p.name not in {'bios.o','sh2_interp.o','sh2_decoder.o','m68k.o'}]]
    subprocess.run(['c++','-std=c++20','-O2','-pthread','-I'+str(ROOT/'cache/validation-sdk/include'),
        str(ROOT/'tests/saturn_session.cpp'),str(ROOT/'src/saturn/session.cpp'),str(ROOT/'src/saturn/backup_store.cpp'),*map(str,objects),
        '-Wl,--gc-sections','-L'+str(ROOT/'build/tools'),'-lalpha_chd','-Wl,-rpath,'+str(ROOT/'build/tools'),'-l:libsodium.so.23','-lm','-o',str(exe)],check=True)
    with tempfile.TemporaryDirectory(prefix='alpha-saturn-session-') as temporary:
        run=subprocess.run([str(exe),str(ROOT.parent/'upload/Street Fighter Zero 3 (Japan).chd'),str(Path(temporary)/'zero3.bup')],capture_output=True,text=True)
    (ROOT/'evidence/saturn_session.log').write_text(run.stdout+run.stderr)
    if run.returncode:raise SystemExit(run.stderr)
    reports=[json.loads(line) for line in run.stdout.splitlines() if line.startswith('{')]
    if len(reports)!=1:raise SystemExit('Expected one session result')
    report=reports[0];report['windows_verified']=False
    (ROOT/'evidence/saturn_session.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
if __name__=='__main__':main()
