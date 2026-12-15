#!/usr/bin/env python3
"""Cumulative MAX presentation correction over immutable delivered Patch16."""
import hashlib,json,zipfile
from pathlib import Path
from package_beta_patch import forbidden
ROOT=Path(__file__).resolve().parents[1]
def sha(b):return hashlib.sha256(b).hexdigest()
def main():
 parent=ROOT.parent/'Alpha_Anthology_Beta_02_Patch_16_Windows_x64.zip';assert sha(parent.read_bytes())=='fa53fe0f0ca860a8ea9d40292ad272391682c122ffef77d347cb259438555200'
 proof=json.loads((ROOT/'evidence/max17/Windows_Build_Verification.json').read_text());assert proof['passed']
 with zipfile.ZipFile(parent)as z:
  assert z.testzip()is None;payload={n:z.read(n)for n in z.namelist()if n not in {'BUILD_MANIFEST.json','PATCH_MANIFEST.json'}};build=json.loads(z.read('BUILD_MANIFEST.json'));patch=json.loads(z.read('PATCH_MANIFEST.json'))
  for row in patch['files']:assert sha(payload[row['path']])==row['sha256']
 unchanged={n:sha(payload[n])for n in ['AlphaNaomi.exe','AlphaDreamcast.exe','AlphaSaturn.exe','AlphaPublicity.exe']}
 for name,folder in [('AlphaAnthology.exe','collection_windows'),('AlphaMax.exe','max_windows')]:
  b=(ROOT/'build'/folder/name).read_bytes();assert sha(b)==proof['players'][name]['sha256']and b'Beta 02 Patch 17'in b;payload[name]=b
 payload['READ_ME_BETA_02_PATCH_17.txt']=(ROOT/'docs/READ_ME_BETA_02_PATCH_17.txt').read_bytes()
 for name in ['Windows_Build_Verification.json','Frame_Pacing_Checks.json','Present_Overlap_Checks.json','Unchanged_Game_Render_Audio.json']:
  payload['Verification/MAX_17/'+name]=(ROOT/'evidence/max17'/name).read_bytes()
 assert all(not forbidden(n)for n in payload)and all(sha(payload[n])==digest for n,digest in unchanged.items())
 assert not any(Path(n).name.lower()=='sfzch.zip'or Path(n).suffix.lower()in {'.mp3','.opus','.flac','.ogg','.vmu','.vms','.vmi','.dci'}for n in payload)
 versions=dict(build['component_versions']);versions.update({'AlphaAnthology.exe':'Beta 02 Patch 17','AlphaMax.exe':'Beta 02 Patch 17'})
 for name,label in versions.items():assert label.encode()in payload[name]
 baseline={r['path']:r for r in build['files']};old={r['path']:r for r in patch['files']};rows=[]
 for name,b in sorted(payload.items()):
  row=dict(path=name,bytes=len(b),sha256=sha(b));baseline[name]=row;rows.append(dict(row,previous_sha256=old.get(name,{}).get('previous_sha256')))
 build.update(build='Alpha Anthology Beta 02 Patch 17',fresh_build=False,release_type='cumulative Windows beta patch — MAX presentation correction',component_versions=versions,files=[baseline[k]for k in sorted(baseline)],windows_execution_verified=False)
 patch.update(build=build['build'],component_versions=versions,files=rows,max_evidence='Verification/MAX_17',windows_execution_verified=False)
 output=ROOT.parent/'Alpha_Anthology_Beta_02_Patch_17_Windows_x64.zip';pending=output.with_suffix('.partial.zip')
 with zipfile.ZipFile(pending,'w',zipfile.ZIP_DEFLATED,compresslevel=6)as z:
  for name,b in sorted(payload.items()):z.writestr(name,b)
  z.writestr('BUILD_MANIFEST.json',json.dumps(build,indent=2)+'\n');z.writestr('PATCH_MANIFEST.json',json.dumps(patch,indent=2)+'\n')
 with zipfile.ZipFile(pending)as z:
  assert z.testzip()is None and len(z.namelist())==len(set(z.namelist()))
  for row in rows:assert sha(z.read(row['path']))==row['sha256']
 pending.replace(output);result=dict(passed=True,path=str(output),bytes=output.stat().st_size,sha256=sha(output.read_bytes()),cumulative_over_patch16=True,component_versions=versions,other_players_unchanged=True,owner_game_payloads=0,hyper_audio_payloads=0,save_payloads=0,windows_runtime_fps_measured=False)
 (ROOT/'evidence/beta02_patch17_package.json').write_text(json.dumps(result,indent=2)+'\n');print(json.dumps(result,indent=2))
if __name__=='__main__':main()
