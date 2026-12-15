"""Official cumulative Windows19 patch; preserve accepted unchanged players."""
import argparse,hashlib,json,zipfile
from pathlib import Path
import subprocess
from package_beta_patch import forbidden
from build_cache_guard import verify_link
from verify_beta19 import PARENT_SHA
ROOT=Path(__file__).resolve().parents[1]
def digest(b):return hashlib.sha256(b).hexdigest()
def main():
 p=argparse.ArgumentParser();p.add_argument('--parent',type=Path,required=True);a=p.parse_args();assert digest(a.parent.read_bytes())==PARENT_SHA
 subprocess.run(['python3',str(ROOT/'tools/verify_beta19.py'),'--parent',str(a.parent)],check=True)
 with zipfile.ZipFile(a.parent)as z:
  assert z.testzip()is None;build=json.loads(z.read('BUILD_MANIFEST.json'));patch=json.loads(z.read('PATCH_MANIFEST.json'))
  previous={r['path']:r for r in patch['files']};payload={}
  for name in z.namelist():
   if name in ['BUILD_MANIFEST.json','PATCH_MANIFEST.json']:continue
   data=z.read(name);assert digest(data)==previous[name]['sha256']
   if name.startswith('READ_ME_BETA_02_PATCH_'):continue
   target='Verification/Historical_Patch18/'+name.removeprefix('Verification/')if name.startswith('Verification/')else name
   payload[target]=data
  unchanged={n:digest(payload[n])for n in ['AlphaMax.exe','AlphaNaomi.exe','AlphaDreamcast.exe']}
 for name,folder in [('AlphaAnthology.exe','collection_windows'),('AlphaSaturn.exe','saturn_windows'),('AlphaPublicity.exe','publicity_windows')]:
  binary=ROOT/'build'/folder/name;verify_link(binary);payload[name]=binary.read_bytes()
 payload['READ_ME_BETA_02_PATCH_19.txt']=(ROOT/'docs/READ_ME_BETA_02_PATCH_19.txt').read_bytes()
 evidence={
  'CP_Backgrounds/Projection_Verification.json':'publicity22/Projection_Verification.json',
  'CP_Backgrounds/All_Stages_Both_Corners.png':'publicity22/Live_Stages_Both_Corners.png',
  'CP_Backgrounds/Ryu_Before_After.png':'publicity22/Ryu_Missing_Scenery_Before_After.png',
  'CP_Backgrounds/Ryu_Both_Corners.png':'publicity22/Ryu_Corrected_Both_Corners.png',
  'CP_Meters/Verification.json':'publicity23/Meter_Verification.json',
  'CP_Meters/Before_After.png':'publicity23/Super_Meters_Before_After.png',
  'CP_Meters/Original_4_3.json':'publicity23/Final_4_3_Verification.json',
  'CP_Meters/Stale_Shader_Rejection.json':'publicity23/Shader_Stale_Content_Checks.json',
  'CP_Meters/Windows_Build.json':'publicity23/Windows_Verification.json',
  'Saturn_Backgrounds/Verification.json':'saturn21/Verification.json',
  'Saturn_Backgrounds/Actual_HUD_Both_Corners.png':'saturn21/Saturn_Actual_HUD_Both_Corners.png',
  'Saturn_Map/Verification.json':'saturn_map23/Verification.json',
  'Saturn_ISM/Verification.json':'saturn_ism24/Verification.json',
  'Saturn_ISM/Prebattle_Before_After.png':'saturn_ism24/Prebattle_ISM_Before_After.png',
  'Saturn_ISM/Postwin_Before_After.png':'saturn_ism24/Postwin_ISM_Before_After.png',
  'Release_Verification.json':'beta02_patch19_release.json'}
 for name,path in evidence.items():payload['Verification/Current_19/'+name]=(ROOT/'evidence'/path).read_bytes()
 assert all(not forbidden(n)and Path(n).suffix.lower()not in ['.vmu','.vms','.vmi','.dci']for n in payload)
 assert all(digest(payload[n])==sha for n,sha in unchanged.items())
 versions=dict(build['component_versions']);versions.update({n:'Beta 02 Patch 19'for n in ['AlphaAnthology.exe','AlphaSaturn.exe','AlphaPublicity.exe']})
 for name,label in versions.items():assert label.encode()in payload[name]
 baseline={r['path']:r for r in build['files']if not r['path'].startswith(('Verification/','READ_ME_BETA_02_PATCH_'))and not forbidden(r['path'])}
 rows=[]
 for name,data in sorted(payload.items()):
  row=dict(path=name,bytes=len(data),sha256=digest(data));baseline[name]=row;rows.append(dict(row,previous_sha256=previous.get(name,{}).get('previous_sha256')))
 build.update(build='Alpha Anthology Beta 02 Patch 19',patch_number=19,source_checkpoint=134,official_beta_build=True,fresh_build=False,release_type='cumulative Windows beta update',component_versions=versions,files=[baseline[n]for n in sorted(baseline)],changed_executable_build_receipts_verified=True,windows_execution_verified=False,saturn_map_windows_retest_pending=True,cp_changer_native_hz=59.6294,hyper_audio_payloads=0,user_save_payloads=0)
 patch.update(build=build['build'],patch_number=19,source_checkpoint=134,files=rows,component_versions=versions,windows_execution_verified=False,cumulative=True,installation='Extract beside AlphaAnthology.exe in the existing Beta01 folder and replace supplied files; retain games, saves, preferences and HYPER Opus music.')
 output=ROOT.parent/'Alpha_Anthology_Beta_02_Patch_19_Windows_x64.zip';assert not output.exists();pending=output.with_suffix('.partial.zip')
 with zipfile.ZipFile(pending,'w',zipfile.ZIP_DEFLATED,compresslevel=6)as z:
  for name,data in sorted(payload.items()):z.writestr(name,data)
  z.writestr('BUILD_MANIFEST.json',json.dumps(build,indent=2)+'\n');z.writestr('PATCH_MANIFEST.json',json.dumps(patch,indent=2)+'\n')
 with zipfile.ZipFile(pending)as z:
  assert z.testzip()is None and len(z.namelist())==len(set(z.namelist()))
  for row in rows:assert digest(z.read(row['path']))==row['sha256']
 pending.replace(output)
 result=dict(passed=True,path=str(output),bytes=output.stat().st_size,sha256=digest(output.read_bytes()),component_versions=versions,cumulative_over_patch18=True,base_build='Beta01',changed_executables_have_content_bound_receipts=True,unchanged_parent_components=unchanged,game_media_payloads=0,hyper_audio_payloads=0,save_payloads=0,windows_execution_measured=False,saturn_map_windows_retest_pending=True)
 (ROOT/'evidence/beta02_patch19_package.json').write_text(json.dumps(result,indent=2)+'\n');print(json.dumps(result,indent=2))
if __name__=='__main__':main()
