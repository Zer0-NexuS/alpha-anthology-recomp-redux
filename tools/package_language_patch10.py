#!/usr/bin/env python3
"""Package the cumulative bilingual Windows beta without owner media/music/saves."""
import hashlib,json,zipfile
from pathlib import Path
from package_beta_patch import forbidden,windows
ROOT=Path(__file__).resolve().parents[1]
def sha(b):return hashlib.sha256(b).hexdigest()
def main():
 prior=ROOT.parent/'Alpha_Anthology_Beta_02_Patch_09_Windows_x64.zip';assert sha(prior.read_bytes())=='7fd9638b9f45392e282282accaa24f35d59b9079de4fc44b89df6c9744309116'
 with zipfile.ZipFile(prior)as z:
  assert z.testzip()is None;payload={n:z.read(n)for n in z.namelist()if n not in ['BUILD_MANIFEST.json','PATCH_MANIFEST.json']};build=json.loads(z.read('BUILD_MANIFEST.json'));patch=json.loads(z.read('PATCH_MANIFEST.json'))
  for r in patch['files']:
   if r['path']in payload:assert sha(payload[r['path']])==r['sha256']and len(payload[r['path']])==r['bytes']
 proof=json.loads((ROOT/'evidence/language/verification.json').read_text());assert proof['player_patch_release_ready']
 for name,rel,key in [('AlphaAnthology.exe','build/collection_windows/AlphaAnthology.exe','selector_executable_sha256'),('AlphaNaomi.exe','cache/windows_candidates/AlphaNaomi_English_Candidate.exe','naomi_executable_sha256'),('AlphaDreamcast.exe','build/dreamcast_windows/AlphaDreamcast.exe','dreamcast_executable_sha256')]:
  p=ROOT/rel;windows(p);data=p.read_bytes();assert sha(data)==proof[key]and b'Beta 02 Patch 10'in data;payload[name]=data
 payload['READ_ME_BETA_02_PATCH_10.txt']=(ROOT/'docs/READ_ME_BETA_02_PATCH_10.txt').read_bytes()
 payload['licenses/DreamRecomp/DREAMCAST_MATCHING_SERVICE.md']=(ROOT/'docs/DREAMCAST_MATCHING_SERVICE.md').read_bytes()
 for p in sorted((ROOT/'evidence/language').iterdir()):
  if p.is_file()and p.suffix in {'.png','.json','.log'}:payload['Verification/Language/'+p.name]=p.read_bytes()
 for n in payload:assert not forbidden(n),n
 assert not any('vmu'in Path(n).name.lower()and Path(n).suffix.lower()in {'.bin','.vms','.vmi','.dci','.vmu'}for n in payload)
 versions=dict(build['component_versions']);versions.update({n:'Beta 02 Patch 10'for n in ['AlphaAnthology.exe','AlphaNaomi.exe','AlphaDreamcast.exe']})
 for n,label in versions.items():assert label.encode()in payload[n],n
 base={r['path']:r for r in build['files']};old={r['path']:r for r in patch['files']};rows=[]
 for n,b in sorted(payload.items()):
  row=dict(path=n,bytes=len(b),sha256=sha(b));base[n]=row;rows.append(dict(row,previous_sha256=old.get(n,{}).get('previous_sha256')))
 build.update(build='Alpha Anthology Beta 02 Patch 10',fresh_build=False,release_type='cumulative beta patch — English and exclusive language saves',component_versions=versions,files=[base[k]for k in sorted(base)],windows_execution_verified=False)
 patch.update(build=build['build'],component_versions=versions,files=rows,language_evidence='Verification/Language/verification.json',windows_execution_verified=False)
 output=ROOT.parent/'Alpha_Anthology_Beta_02_Patch_10_Windows_x64.zip';pending=output.with_suffix('.partial.zip')
 with zipfile.ZipFile(pending,'w',zipfile.ZIP_DEFLATED,compresslevel=6)as z:
  for n,b in sorted(payload.items()):z.writestr(n,b)
  z.writestr('BUILD_MANIFEST.json',json.dumps(build,indent=2)+'\n');z.writestr('PATCH_MANIFEST.json',json.dumps(patch,indent=2)+'\n')
 with zipfile.ZipFile(pending)as z:
  assert z.testzip()is None and len(z.namelist())==len(set(z.namelist()))
  for row in rows:assert sha(z.read(row['path']))==row['sha256']
 pending.replace(output);r=dict(passed=True,path=str(output),bytes=output.stat().st_size,sha256=sha(output.read_bytes()),members=len(payload)+2,cumulative_over_patch09=True,hyper_audio_payloads=0,owner_game_payloads=0,user_save_payloads=0,component_versions=versions,windows_execution_verified=False)
 (ROOT/'evidence/beta02_patch10_package.json').write_text(json.dumps(r,indent=2)+'\n');print(json.dumps(r,indent=2))
if __name__=='__main__':main()
