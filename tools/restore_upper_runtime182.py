"""Restore original Upper test data from the protected, exact Beta01 input."""
import argparse,hashlib,json,zipfile
from pathlib import Path
from verified_module import ROOT

def main():
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('source',type=Path);a=p.parse_args()
 with a.source.open('rb')as f:sha=hashlib.file_digest(f,'sha256').hexdigest()
 assert a.source.stat().st_size==429897052 and sha=='50ccff63b38f9139b3320022f51c2bf6795500170d3c813ba355848519cf5dde'
 destination=ROOT/'build/runtime/upper';rows=[];payloads=[]
 with zipfile.ZipFile(a.source)as z:
  manifest=json.loads(z.read('BUILD_MANIFEST.json'));wanted={r['path']:r for r in manifest['files']if r['path'].startswith('data/upper/')}
  names=[n for n in z.namelist()if n.startswith('data/upper/')and not n.endswith('/')];assert len(names)==len(wanted)==109 and len(set(names))==109
  for name in sorted(names):
   rel=Path(name).relative_to('data/upper');assert '..'not in rel.parts
   b=z.read(name);r=wanted[name];digest=hashlib.sha256(b).hexdigest();assert len(b)==r['bytes']and digest==r['sha256'],name
   target=destination/rel
   if target.exists():assert target.is_file()and target.read_bytes()==b,'Existing Upper input differs: '+str(target)
   payloads.append((target,b));rows.append({'path':name,'bytes':len(b),'sha256':digest})
 for target,b in payloads:
  target.parent.mkdir(parents=True,exist_ok=True)
  if not target.exists():pending=target.with_name(target.name+'.restore-partial');pending.write_bytes(b);pending.replace(target)
  assert hashlib.sha256(target.read_bytes()).hexdigest()==hashlib.sha256(b).hexdigest()
 assert next(r for r in rows if r['path']=='data/upper/program.bin')['sha256']=='87a1a6cc6350ffe19d177678fd7fa533b2f62287f507e4e2f34b93ee218680ee'
 proof={'source_name':'Alpha_Anthology_Beta_01_Windows_x64.zip','source_library_file_id':'private backup reference','source_version':0,'source_bytes':429897052,'source_sha256':sha,'selected_member_CRC_and_original_manifest_SHA_verified':True,'files':rows,'total_bytes':sum(r['bytes']for r in rows),'destination':str(destination),'runtime_executed':False}
 (ROOT/'evidence/upper182/Original_Runtime_Restoration.json').write_text(json.dumps(proof,indent=2)+'\n');print('Verified original Upper runtime:',len(rows),'members,',proof['total_bytes'],'bytes; not executed.')
if __name__=='__main__':main()
