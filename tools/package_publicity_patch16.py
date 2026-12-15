#!/usr/bin/env python3
"""Cumulative Windows patch over the delivered, complete NAOMI/Dreamcast15."""
import hashlib,json,struct,zipfile
from pathlib import Path
from package_beta_patch import forbidden
ROOT=Path(__file__).resolve().parents[1]
def sha(b):return hashlib.sha256(b).hexdigest()
def main():
 parent=ROOT.parent/'Alpha_Anthology_Beta_02_Patch_15_Windows_x64.zip'
 assert sha(parent.read_bytes())=='2be0ac48d7eeed831218351a039062027401ee4c25a526654c2dfdf3f596e370'
 proof=json.loads((ROOT/'evidence/publicity16/Windows_Build_Verification.json').read_text());assert proof['passed']
 with zipfile.ZipFile(parent)as z:
  assert z.testzip()is None;payload={n:z.read(n)for n in z.namelist()if n not in {'BUILD_MANIFEST.json','PATCH_MANIFEST.json'}};build=json.loads(z.read('BUILD_MANIFEST.json'));patch=json.loads(z.read('PATCH_MANIFEST.json'))
  for row in patch['files']:assert sha(payload[row['path']])==row['sha256']
  dc=json.loads(z.read('Verification/Dreamcast_15/English_Selection_Verification.json'));assert dc['passed']and dc['all_three_screens_verified']
 unchanged={n:sha(payload[n])for n in ['AlphaNaomi.exe','AlphaDreamcast.exe','AlphaMax.exe','AlphaSaturn.exe']}
 for name,folder in [('AlphaAnthology.exe','collection_windows'),('AlphaPublicity.exe','publicity_windows')]:
  b=(ROOT/'build'/folder/name).read_bytes();assert sha(b)==proof['players'][name]['sha256']and b'Beta 02 Patch 16'in b and b'(Capcom Power System Changer)'in b
  payload[name]=b
 payload['READ_ME_BETA_02_PATCH_16.txt']=(ROOT/'docs/READ_ME_BETA_02_PATCH_16.txt').read_bytes()
 for name in ['Windows_Build_Verification.json','Native_Options_Verification.json','Native_Stage_Verification.json','Menu_Options_Checks.log','Native_Window_Checks.log','Selector_Checks.json','Selector_Name.png','Region_Selection.png','Menu_Video_Options.png','Stage_Coverage_Audit_1.png','Stage_Coverage_Audit_2.png']:
  payload['Verification/Changer_16/'+name]=(ROOT/'evidence/publicity16'/name).read_bytes()
 for name in ['usa-wide/USA_5000.png','two-player/USA_2400.png']:
  payload['Verification/Changer_16/'+name]=(ROOT/'evidence/publicity16'/name).read_bytes()
 assert all(not forbidden(n)for n in payload)
 assert not any(Path(n).name.lower()=='sfzch.zip'or Path(n).suffix.lower()in {'.mp3','.opus','.flac','.ogg','.vmu','.vms','.vmi','.dci'}for n in payload)
 assert all(sha(payload[n])==digest for n,digest in unchanged.items())
 versions=dict(build['component_versions']);versions.update({'AlphaAnthology.exe':'Beta 02 Patch 16','AlphaPublicity.exe':'Beta 02 Patch 16'})
 for name,label in versions.items():assert label.encode()in payload[name]
 baseline={r['path']:r for r in build['files']};old={r['path']:r for r in patch['files']};rows=[]
 for n,b in sorted(payload.items()):
  row=dict(path=n,bytes=len(b),sha256=sha(b));baseline[n]=row;rows.append(dict(row,previous_sha256=old.get(n,{}).get('previous_sha256')))
 build.update(build='Alpha Anthology Beta 02 Patch 16',fresh_build=False,release_type='cumulative Windows beta patch — Capcom Power System Changer options and widescreen',component_versions=versions,files=[baseline[k]for k in sorted(baseline)],windows_execution_verified=False)
 patch.update(build=build['build'],component_versions=versions,files=rows,changer_evidence='Verification/Changer_16',windows_execution_verified=False)
 output=ROOT.parent/'Alpha_Anthology_Beta_02_Patch_16_Windows_x64.zip';pending=output.with_suffix('.partial.zip')
 with zipfile.ZipFile(pending,'w',zipfile.ZIP_DEFLATED,compresslevel=6)as z:
  for n,b in sorted(payload.items()):z.writestr(n,b)
  z.writestr('BUILD_MANIFEST.json',json.dumps(build,indent=2)+'\n');z.writestr('PATCH_MANIFEST.json',json.dumps(patch,indent=2)+'\n')
 with zipfile.ZipFile(pending)as z:
  assert z.testzip()is None and len(z.namelist())==len(set(z.namelist()))
  for row in rows:assert sha(z.read(row['path']))==row['sha256']
 pending.replace(output);report=dict(passed=True,path=str(output),bytes=output.stat().st_size,sha256=sha(output.read_bytes()),members=len(payload)+2,cumulative_over_patch15=True,component_versions=versions,owner_game_payloads=0,hyper_audio_payloads=0,save_payloads=0,naomi_dreamcast_max_saturn_unchanged=True,windows_execution_verified=False)
 (ROOT/'evidence/beta02_patch16_package.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
if __name__=='__main__':main()
