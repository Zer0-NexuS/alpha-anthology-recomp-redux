#!/usr/bin/env python3
"""Combined NAOMI callback and Dreamcast English fix over delivered Patch14.

Bind packaged executable bytes to the checked build, not a stale staging folder.
Windows hardware performance acceptance remains a separate owner measurement.
"""
import hashlib,json,struct,zipfile
from pathlib import Path
from package_beta_patch import forbidden
ROOT=Path(__file__).resolve().parents[1]
def sha(b):return hashlib.sha256(b).hexdigest()
def validate_player(name,data,proof,dreamcast_proof):
 assert data[:2]==b'MZ'and struct.unpack_from('<H',data,struct.unpack_from('<I',data,0x3c)[0]+4)[0]==0x8664
 assert b'Beta 02 Patch 15'in data
 if name=='AlphaNaomi.exe':assert sha(data)==proof['sha256']and b'Beta-02-Patch-15-NAOMI'in data and b'borrowed_vram=true'in data and b'Native game function identity mismatch: 8c0340b4'in data
 if name=='AlphaDreamcast.exe':assert sha(data)==dreamcast_proof['sha256']and b'Beta-02-Patch-15-Dreamcast'in data
def main():
 parent=ROOT.parent/'Alpha_Anthology_Beta_02_Patch_14_Windows_x64.zip'
 assert sha(parent.read_bytes())=='d165fd7a0682b0a984c9a4bf1fb2ef09af80c42a85130e46c7b793e47cd02806'
 dreamcast=json.loads((ROOT/'evidence/dreamcast15/English_Selection_Verification.json').read_text())
 assert dreamcast['passed']and dreamcast['all_three_screens_verified'], 'Complete Dreamcast fixes before packaging'
 dreamcast_proof=json.loads((ROOT/'evidence/dreamcast15/Windows_Build.json').read_text())
 assert dreamcast_proof['passed']and dreamcast_proof['sha256']==dreamcast['windows_executable_sha256']
 selection=json.loads((ROOT/'reference/dreamcast_selection_english.json').read_text())
 assert not selection['visual_verification_pending']and selection['english_sha256']==dreamcast['english_sha256']
 proof=json.loads((ROOT/'evidence/naomi15/Windows_Build.json').read_text())
 parity=json.loads((ROOT/'evidence/naomi15/Native_Comparison.json').read_text())
 assert proof['passed']and proof['version_bytes_verified']and parity['passed']
 assert proof['build_id']=='Beta-02-Patch-15-NAOMI'
 with zipfile.ZipFile(parent)as z:
  assert z.testzip()is None
  payload={n:z.read(n)for n in z.namelist()if n not in ['BUILD_MANIFEST.json','PATCH_MANIFEST.json']}
  build=json.loads(z.read('BUILD_MANIFEST.json'));patch=json.loads(z.read('PATCH_MANIFEST.json'))
  for row in patch['files']:assert sha(payload[row['path']])==row['sha256']
 for name,folder in [('AlphaAnthology.exe','collection_windows'),('AlphaNaomi.exe','naomi_windows'),('AlphaDreamcast.exe','dreamcast_windows')]:
  data=(ROOT/'build'/folder/name).read_bytes()
  validate_player(name,data,proof,dreamcast_proof)
  payload[name]=data
 payload['READ_ME_BETA_02_PATCH_15.txt']=(ROOT/'docs/READ_ME_BETA_02_PATCH_15.txt').read_bytes()
 for name in ['Windows_Build.json','Native_Comparison.json','Callback_Before.json','Callback_After.json','Literal_Closure_Checks.json','Owner_Run_Summary.json']:
  payload['Verification/NAOMI_15/'+name]=(ROOT/'evidence/naomi15'/name).read_bytes()
 for name in ['English_Selection_Verification.json','Windows_Build.json','Selection_Read_Checks.json','Original_Tile_Decoder_Check.json','Formation_Stream_Checks.json','Dreamcast_Patch15_English_Selection_Preview.png','Dreamcast_Map_Japanese_Text_Removed.png']:
  payload['Verification/Dreamcast_15/'+name]=(ROOT/'evidence/dreamcast15'/name).read_bytes()
 assert all(not forbidden(n)for n in payload)
 assert not any(Path(n).name.lower()=='sfzch.zip'or Path(n).suffix.lower()in {'.mp3','.opus','.flac','.ogg','.vmu','.vms','.vmi','.dci'}for n in payload)
 versions=dict(build['component_versions']);versions.update({'AlphaAnthology.exe':'Beta 02 Patch 15','AlphaNaomi.exe':'Beta 02 Patch 15','AlphaDreamcast.exe':'Beta 02 Patch 15'})
 for name,label in versions.items():assert label.encode()in payload[name]
 baseline={r['path']:r for r in build['files']};old={r['path']:r for r in patch['files']};rows=[]
 for n,data in sorted(payload.items()):
  row=dict(path=n,bytes=len(data),sha256=sha(data));baseline[n]=row;rows.append(dict(row,previous_sha256=old.get(n,{}).get('previous_sha256')))
 build.update(build='Alpha Anthology Beta 02 Patch 15',fresh_build=False,release_type='cumulative Windows beta patch — NAOMI crash and Dreamcast English fixes',component_versions=versions,files=[baseline[k]for k in sorted(baseline)],windows_execution_verified=False)
 patch.update(build=build['build'],component_versions=versions,files=rows,naomi_evidence='Verification/NAOMI_15',dreamcast_evidence='Verification/Dreamcast_15',windows_execution_verified=False)
 output=ROOT.parent/'Alpha_Anthology_Beta_02_Patch_15_Windows_x64.zip';pending=output.with_suffix('.partial.zip')
 with zipfile.ZipFile(pending,'w',zipfile.ZIP_DEFLATED,compresslevel=6)as z:
  for n,data in sorted(payload.items()):z.writestr(n,data)
  z.writestr('BUILD_MANIFEST.json',json.dumps(build,indent=2)+'\n');z.writestr('PATCH_MANIFEST.json',json.dumps(patch,indent=2)+'\n')
 with zipfile.ZipFile(pending)as z:
  assert z.testzip()is None and len(z.namelist())==len(set(z.namelist()))
  for row in rows:assert sha(z.read(row['path']))==row['sha256']
  assert sha(z.read('AlphaNaomi.exe'))==proof['sha256']
  assert sha(z.read('AlphaDreamcast.exe'))==dreamcast_proof['sha256']
 pending.replace(output)
 report=dict(passed=True,path=str(output),bytes=output.stat().st_size,sha256=sha(output.read_bytes()),members=len(payload)+2,cumulative_over_patch14=True,component_versions=versions,naomi_matches_checked_executable=True,dreamcast_matches_checked_executable=True,dreamcast_visual_checks_passed=True,owner_game_payloads=0,hyper_audio_payloads=0,save_payloads=0,windows_execution_verified=False,sustained_60fps_verified=False)
 (ROOT/'evidence/beta02_patch15_package.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
if __name__=='__main__':main()
