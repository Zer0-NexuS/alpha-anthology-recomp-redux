#!/usr/bin/env python3
"""Extract Hyper's actual 0x1200-entry sound table and its original Y streams."""
from pathlib import Path
import hashlib,json,struct
R=Path(__file__).resolve().parent
X=R.parent/'anthology/all_x'
B=(X/'X_0544.dec').read_bytes(); base=0x5cb300-0x1f0000
out=R/'build/hyper_audio';out.mkdir(exist_ok=True)
y=json.loads((R.parent/'anthology/tools/Anthology_Tools_and_Manifests/Analysis/Y_DATA_manifest.json').read_text())
rows=[];ids=set()
for c in range(0x1200):
 b=B[base+c*8:base+(c+1)*8];kind=b[0]&127
 assert kind<45
 r=dict(command=c,kind=kind,record=b.hex())
 if kind==1:r['y_index']=b[4]+((b[6]&127)<<8);ids.add(r['y_index'])
 rows.append(r)
manifest=[]
with (R.parent/'anthology/disc/Y_DATA.BIN').open('rb') as f:
 for i in sorted(ids):
  r=y[i];f.seek(r['offset']);b=f.read(r['size']);assert hashlib.sha256(b).hexdigest()==r['sha256']
  (out/r['file']).write_bytes(b);manifest.append(r)
programs=[]
for p in X.glob('X_*.raw'):
 with p.open('rb') as f:head=f.read(16)
 if head.startswith(bytes.fromhex('f3ed5631')):programs.append(dict(file=p.name,size=p.stat().st_size))
report=dict(table_runtime_address='0x5cb300',table_module_offset=hex(base),table_proof='MIPS 0x5aa178..0x5aa184 computes 0x5cb300 + command*8; bound 0x1200 at 0x5aa114',candidate_table_correction='Previous 0x5cbd00 candidate started 320 commands too late.',qsound_programs=sorted(programs,key=lambda p:p['file']),hyper_qsound_program_found=False,backend='Original Anthology ADX and Sony ADPCM assets',commands=rows,streams=manifest)
(R/'build/hyper_audio_manifest.json').write_text(json.dumps(report,indent=2)+'\n')
print(len(ids),'streams,',sum(r['size'] for r in manifest),'bytes')
