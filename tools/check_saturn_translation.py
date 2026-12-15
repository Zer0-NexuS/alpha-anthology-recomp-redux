#!/usr/bin/env python3
"""Verify every supplied translated file through the player's real disc map."""
from pathlib import Path
import json,hashlib,subprocess,sys,zipfile
from saturn_disc import RawChd,SaturnIso
ROOT=Path(__file__).resolve().parents[1];work=ROOT/'build/saturn_translation';disc=ROOT.parent/'upload/Street Fighter Zero 3 (Japan).chd'
raw=RawChd(disc);iso=SaturnIso(raw);entry=next(e for e in iso.entries if e['path']=='/1STREAD.PRG');original=hashlib.sha256(iso.read(entry['lba']*2048,entry['size'])).digest();raw.close()
rows=[]
with zipfile.ZipFile(work/'english-standard.ssp') as z:
 for info in z.infolist():
  if not info.filename.endswith('._RPL'):continue
  data=z.read(info);rows.append('{'+json.dumps('/'+info.filename[:-5])+','+str(len(data))+',{'+','.join(str(v) for v in hashlib.sha256(data).digest())+'}}')
(work/'translation_expected.inc').write_text('static const unsigned char original_program_sha256[32]={'+','.join(str(b) for b in original)+'};\nstatic const expected_file expected[]={\n'+',\n'.join(rows)+'\n};\n')
ref=Path('/tmp/alpha-saturn-reference');inc=[ref/'include',ROOT/'src/saturn',ROOT/'third_party/SaturnRecomp/recompiler/include',ROOT/'third_party/SaturnRecomp/runner/include',ROOT/'cache/validation-sdk/include',work];exe=work/'translation-check'
subprocess.run(['cc','-std=gnu11','-O2',*['-I'+str(p) for p in inc],str(ROOT/'tests/saturn_translation.c'),*[str(ref/(n+'.o')) for n in ['disc','chd_disc','translation','miniz']],'-L'+str(ROOT/'build/tools'),'-lalpha_chd','-Wl,-rpath,'+str(ROOT/'build/tools'),'-l:libsodium.so.23','-lm','-o',str(exe)],check=True)
r=subprocess.run([str(exe),str(disc),str(ROOT/'data/saturn/english-3.0b.apatch'),str(work/'native-data-check.cache')],capture_output=True,text=True);(work/'native-data-check.log').write_text(r.stdout+r.stderr);print(r.stdout+r.stderr);rows=[json.loads(l) for l in r.stdout.splitlines() if l.startswith('{')]
if r.returncode or len(rows)!=1:raise SystemExit(r.returncode or 1)
report=rows[0];report['sources']={str(p.relative_to(ROOT)):hashlib.sha256(p.read_bytes()).hexdigest() for p in [ROOT/'src/saturn/translation.c',ROOT/'src/saturn/translation.h',ROOT/'src/saturn/chd_disc.c',ROOT/'src/saturn/translation_identity.h',ROOT/'tests/saturn_translation.c']};(ROOT/'evidence/saturn_translation_native_reads.json').write_text(json.dumps(report,indent=2)+'\n')
