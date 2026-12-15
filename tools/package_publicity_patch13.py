#!/usr/bin/env python3
"""Cumulative Windows-only PUBLICITY integration patch over immutable Patch12."""
import hashlib,json,struct,zipfile
from pathlib import Path
from package_beta_patch import forbidden
ROOT=Path(__file__).resolve().parents[1]
def sha(b):return hashlib.sha256(b).hexdigest()
def main():
 previous=ROOT.parent/'Alpha_Anthology_Beta_02_Patch_12_Windows_x64.zip'
 assert sha(previous.read_bytes())=='7c70cda0218f4b13d445c7dc36f986e9ee2acdd693496c8a7077f6780e577e2e'
 proof=json.loads((ROOT/'evidence/publicity13/Publicity_Verification.json').read_text());assert proof['passed']
 with zipfile.ZipFile(previous)as z:
  assert z.testzip()is None;payload={n:z.read(n)for n in z.namelist()if n not in ['BUILD_MANIFEST.json','PATCH_MANIFEST.json']};build=json.loads(z.read('BUILD_MANIFEST.json'));patch=json.loads(z.read('PATCH_MANIFEST.json'))
  for row in patch['files']:assert sha(payload[row['path']])==row['sha256']
 for name,folder in [('AlphaAnthology.exe','collection_windows'),('AlphaPublicity.exe','publicity_windows')]:
  data=(ROOT/'build'/folder/name).read_bytes();assert sha(data)==proof['players'][name]['sha256'];payload[name]=data
 payload['data/menu/publicity-cartridge.rgba']=(ROOT/'build/runtime/menu/publicity-cartridge.rgba').read_bytes()
 payload['READ_ME_BETA_02_PATCH_13.txt']=(ROOT/'docs/READ_ME_BETA_02_PATCH_13.txt').read_bytes()
 for name in ['LICENSE','THIRD_PARTY_NOTICES.md','LOCAL_PATCHES.md']:payload['Licenses/Publicity/'+name]=(ROOT/'third_party/publicity-cps2recomp'/name).read_bytes()
 payload['Licenses/Publicity/Corresponding_Source.txt']=b'Project source and rebuild cache: https://github.com/Zer0-NexuS/alpha-anthology-recomp-redux\nUpstream: https://github.com/tmcleroy/cps2recomp/tree/63e9217db4ead83c9458a03bb273c098f71fed81\n'
 for p in sorted((ROOT/'evidence/publicity13').rglob('*')):
  if p.is_file()and p.suffix in {'.png','.json','.log'}:payload['Verification/Publicity_13/'+p.relative_to(ROOT/'evidence/publicity13').as_posix()]=p.read_bytes()
 assert all(not forbidden(n)for n in payload)
 assert not any(Path(n).name.lower()=='sfzch.zip'or Path(n).suffix.lower()in {'.mp3','.opus','.flac','.ogg','.vmu','.vms','.vmi','.dci'}for n in payload)
 versions=dict(build['component_versions']);versions['AlphaAnthology.exe']='Beta 02 Patch 13';versions['AlphaPublicity.exe']='Beta 02 Patch 13'
 for n,label in versions.items():assert label.encode()in payload[n]
 baseline={r['path']:r for r in build['files']};old={r['path']:r for r in patch['files']};rows=[]
 for n,data in sorted(payload.items()):
  row=dict(path=n,bytes=len(data),sha256=sha(data));baseline[n]=row;rows.append(dict(row,previous_sha256=old.get(n,{}).get('previous_sha256')))
 build.update(build='Alpha Anthology Beta 02 Patch 13',fresh_build=False,release_type='cumulative Windows beta patch — PUBLICITY integration',component_versions=versions,files=[baseline[k]for k in sorted(baseline)],windows_execution_verified=False)
 patch.update(build=build['build'],component_versions=versions,files=rows,publicity_evidence='Verification/Publicity_13',windows_execution_verified=False)
 output=ROOT.parent/'Alpha_Anthology_Beta_02_Patch_13_Windows_x64.zip';pending=output.with_suffix('.partial.zip')
 with zipfile.ZipFile(pending,'w',zipfile.ZIP_DEFLATED,compresslevel=6)as z:
  for n,data in sorted(payload.items()):z.writestr(n,data)
  z.writestr('BUILD_MANIFEST.json',json.dumps(build,indent=2)+'\n');z.writestr('PATCH_MANIFEST.json',json.dumps(patch,indent=2)+'\n')
 with zipfile.ZipFile(pending)as z:
  assert z.testzip()is None and len(z.namelist())==len(set(z.namelist()))
  for row in rows:assert sha(z.read(row['path']))==row['sha256']
 pending.replace(output);report=dict(passed=True,path=str(output),bytes=output.stat().st_size,sha256=sha(output.read_bytes()),members=len(payload)+2,cumulative_over_patch12=True,scope='PUBLICITY and selector; other players unchanged from delivered Patch12',component_versions=versions,owner_game_payloads=0,hyper_audio_payloads=0,save_payloads=0,windows_execution_verified=False)
 (ROOT/'evidence/beta02_patch13_package.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
if __name__=='__main__':main()
