#!/usr/bin/env python3
"""Compose the NAOMI timing/VMU repair over verified cumulative Patch 09."""
import copy,hashlib,json,zipfile
from pathlib import Path
from package_beta_patch import forbidden,windows
ROOT=Path(__file__).resolve().parents[1]
PRIOR_SHA='e8ab20d7f052bef822b5be9a267f61d1fa86542ba0b9fc7e6a013f45a8f67d29'
def sha(data):return hashlib.sha256(data).hexdigest()
def main():
 prior=ROOT.parent/'Alpha_Anthology_Beta_02_Patch_08_Windows_x64.zip';target=ROOT.parent/'Alpha_Anthology_Beta_02_Patch_09_Windows_x64.zip'
 if target.exists():raise ValueError('Patch09 is the protected Dreamcast milestone; prepare the next NAOMI release over that archive instead')
 if sha(prior.read_bytes())!=PRIOR_SHA:raise ValueError('Cumulative Patch 09 archive changed')
 proof=json.loads((ROOT/'evidence/naomi_patch09/verification.json').read_text());exe=ROOT/'build/naomi_windows/AlphaNaomi.exe';windows(exe)
 if not proof['passed']or sha(exe.read_bytes())!=proof['windows_executable_sha256']:raise ValueError('NAOMI verification does not bind current executable')
 if b'Beta 02 Patch 09'not in exe.read_bytes():raise ValueError('NAOMI version label missing')
 with zipfile.ZipFile(prior)as z:
  if z.testzip():raise ValueError('Prior patch CRC failed')
  payload={n:z.read(n)for n in z.namelist()if n not in ['BUILD_MANIFEST.json','PATCH_MANIFEST.json']}
  build=json.loads(z.read('BUILD_MANIFEST.json'));patch=json.loads(z.read('PATCH_MANIFEST.json'))
  for r in patch['files']:
   if r['path']in payload and (sha(payload[r['path']])!=r['sha256']or len(payload[r['path']])!=r['bytes']):raise ValueError('Prior payload changed: '+r['path'])
 payload['AlphaNaomi.exe']=exe.read_bytes()
 selector=ROOT/'build/windows/AlphaAnthology.exe';windows(selector)
 if sha(selector.read_bytes())!=proof['selector_executable_sha256']:raise ValueError('Selector identity differs')
 payload['AlphaAnthology.exe']=selector.read_bytes()
 for p in sorted((ROOT/'evidence/naomi_patch09').iterdir()):
  if p.is_file():payload['Verification/NAOMI_Patch09/'+p.name]=p.read_bytes()
 payload['licenses/DreamRecomp/NAOMI_UPPER.md']=(ROOT/'docs/NAOMI_UPPER.md').read_bytes()
 payload['READ_ME_BETA_02_PATCH_09.txt']=(ROOT/'docs/READ_ME_BETA_02_PATCH_09.txt').read_bytes()
 versions={n:'Beta 02 Patch 07'for n in ['AlphaMax.exe','AlphaSaturn.exe']};versions['AlphaNaomi.exe']='Beta 02 Patch 09';versions['AlphaAnthology.exe']='Beta 02 Patch 09'
 for name,label in versions.items():
  if label.encode()not in payload[name]:raise ValueError('Component label changed: '+name)
 for name in payload:
  if forbidden(name):raise ValueError('Game/audio/save/preferences payload prohibited: '+name)
 base_rows={r['path']:r for r in build['files']};old_rows={r['path']:r for r in patch['files']};new_rows=[]
 for name,data in sorted(payload.items()):
  row={'path':name,'bytes':len(data),'sha256':sha(data)};base_rows[name]=row
  new_rows.append(dict(row,previous_sha256=old_rows.get(name,{}).get('previous_sha256')))
 build.update(build='Alpha Anthology Beta 02 Patch 09',fresh_build=False,release_type='cumulative beta patch',component_versions=versions,files=[base_rows[k]for k in sorted(base_rows)],windows_execution_verified=False)
 patch.update(build=build['build'],component_versions=versions,files=new_rows,naomi_performance_evidence='Verification/NAOMI_Patch09/verification.json',windows_execution_verified=False)
 pending=target.with_suffix('.partial.zip')
 with zipfile.ZipFile(pending,'w',zipfile.ZIP_DEFLATED,compresslevel=6)as z:
  for name,data in sorted(payload.items()):z.writestr(name,data)
  z.writestr('BUILD_MANIFEST.json',json.dumps(build,indent=2)+'\n');z.writestr('PATCH_MANIFEST.json',json.dumps(patch,indent=2)+'\n')
 with zipfile.ZipFile(pending)as z:
  if z.testzip()or len(z.namelist())!=len(set(z.namelist())):raise ValueError('Patch CRC/member check failed')
  for r in new_rows:
   if sha(z.read(r['path']))!=r['sha256']:raise ValueError('Final patch payload changed: '+r['path'])
 pending.replace(target)
 record={'passed':True,'path':str(target),'bytes':target.stat().st_size,'sha256':sha(target.read_bytes()),'members':len(payload)+2,'cumulative':True,'hyper_audio_payloads':0,'user_save_payloads':0,'payloads_rehashed':True,'windows_x64':True,'windows_execution_verified':False}
 (ROOT/'evidence/beta02_patch09_package.json').write_text(json.dumps(record,indent=2)+'\n');print(json.dumps(record,indent=2))
if __name__=='__main__':main()
