#!/usr/bin/env python3
"""Package the Dreamcast milestone over the immutable delivered Patch08."""
import hashlib,json,zipfile
from pathlib import Path
from package_beta_patch import forbidden,windows
ROOT=Path(__file__).resolve().parents[1]
def sha(data):return hashlib.sha256(data).hexdigest()
def main():
 prior=ROOT.parent/'Alpha_Anthology_Beta_02_Patch_08_Windows_x64.zip';target=ROOT.parent/'Alpha_Anthology_Beta_02_Patch_09_Windows_x64.zip'
 assert sha(prior.read_bytes())=='e8ab20d7f052bef822b5be9a267f61d1fa86542ba0b9fc7e6a013f45a8f67d29'
 proof=json.loads((ROOT/'evidence/dreamcast/verification.json').read_text());assert proof['passed']
 with zipfile.ZipFile(prior)as z:
  assert not z.testzip();payload={n:z.read(n)for n in z.namelist()if n not in ['BUILD_MANIFEST.json','PATCH_MANIFEST.json']};build=json.loads(z.read('BUILD_MANIFEST.json'));patch=json.loads(z.read('PATCH_MANIFEST.json'))
  for r in patch['files']:
   if r['path']in payload:assert sha(payload[r['path']])==r['sha256']and len(payload[r['path']])==r['bytes']
 for name,rel,key in [('AlphaAnthology.exe','build/collection_windows/AlphaAnthology.exe','selector_executable_sha256'),('AlphaDreamcast.exe','build/dreamcast_windows/AlphaDreamcast.exe','windows_executable_sha256')]:
  p=ROOT/rel;windows(p);data=p.read_bytes();assert sha(data)==proof[key]and b'Beta 02 Patch 09'in data;payload[name]=data
 payload['licenses/DreamRecomp/DREAMCAST_MATCHING_SERVICE.md']=(ROOT/'docs/DREAMCAST_MATCHING_SERVICE.md').read_bytes()
 payload['READ_ME_BETA_02_PATCH_09.txt']=(ROOT/'docs/READ_ME_DREAMCAST_PATCH_09.txt').read_bytes()
 for p in sorted((ROOT/'evidence/dreamcast').iterdir()):
  if p.is_file()and p.name not in {'Native_Battle_Intermediate.png','intermediate_capture.json'}and p.suffix in {'.json','.log','.png'}:payload['Verification/Dreamcast/'+p.name]=p.read_bytes()
 for name in payload:assert not forbidden(name),name
 assert not any('vmu' in Path(n).name.lower()and Path(n).suffix.lower()in {'.bin','.vms','.vmi','.dci','.vmu'}for n in payload)
 versions=dict(build['component_versions']);versions.update({'AlphaAnthology.exe':'Beta 02 Patch 09','AlphaDreamcast.exe':'Beta 02 Patch 09'})
 for name,label in versions.items():assert label.encode()in payload[name],name
 base={r['path']:r for r in build['files']};old={r['path']:r for r in patch['files']};rows=[]
 for name,data in sorted(payload.items()):
  row=dict(path=name,bytes=len(data),sha256=sha(data));base[name]=row;rows.append(dict(row,previous_sha256=old.get(name,{}).get('previous_sha256')))
 build.update(build='Alpha Anthology Beta 02 Patch 09',fresh_build=False,release_type='cumulative beta patch — Dreamcast integration',component_versions=versions,files=[base[k]for k in sorted(base)],windows_execution_verified=False)
 patch.update(build=build['build'],component_versions=versions,files=rows,dreamcast_evidence='Verification/Dreamcast/verification.json',windows_execution_verified=False)
 pending=target.with_suffix('.partial.zip')
 with zipfile.ZipFile(pending,'w',zipfile.ZIP_DEFLATED,compresslevel=6)as z:
  for name,data in sorted(payload.items()):z.writestr(name,data)
  z.writestr('BUILD_MANIFEST.json',json.dumps(build,indent=2)+'\n');z.writestr('PATCH_MANIFEST.json',json.dumps(patch,indent=2)+'\n')
 with zipfile.ZipFile(pending)as z:
  assert not z.testzip()and len(z.namelist())==len(set(z.namelist()))
  for r in rows:assert sha(z.read(r['path']))==r['sha256']
 pending.replace(target);r=dict(passed=True,path=str(target),bytes=target.stat().st_size,sha256=sha(target.read_bytes()),members=len(payload)+2,cumulative=True,hyper_audio_payloads=0,user_save_payloads=0,original_game_payloads=0,component_versions=versions,windows_execution_verified=False)
 (ROOT/'evidence/beta02_patch09_dreamcast_package.json').write_text(json.dumps(r,indent=2)+'\n');print(json.dumps(r,indent=2))
if __name__=='__main__':main()
