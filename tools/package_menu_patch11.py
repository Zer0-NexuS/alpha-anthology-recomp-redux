#!/usr/bin/env python3
"""Package the four sequentially completed menu/display tasks over Patch10."""
import hashlib,json,zipfile
from pathlib import Path
from package_beta_patch import forbidden,windows
ROOT=Path(__file__).resolve().parents[1]
def sha(b):return hashlib.sha256(b).hexdigest()
def main():
 prior=ROOT.parent/'Alpha_Anthology_Beta_02_Patch_10_Windows_x64.zip';assert sha(prior.read_bytes())=='0577e584d64e0f4579747d7555280bd8bf26a36d1c1287e7ee013c836b2205ab'
 with zipfile.ZipFile(prior)as z:
  assert z.testzip()is None;payload={n:z.read(n)for n in z.namelist()if n not in('BUILD_MANIFEST.json','PATCH_MANIFEST.json')};build=json.loads(z.read('BUILD_MANIFEST.json'));patch=json.loads(z.read('PATCH_MANIFEST.json'))
  for r in patch['files']:
   if r['path']in payload:assert sha(payload[r['path']])==r['sha256']and len(payload[r['path']])==r['bytes']
 for name in('World_Tour','Auto_Load','Save_Warning','Render_Mode'):
  assert json.loads((ROOT/('evidence/menu11/'+name+'_Verification.json')).read_text())['passed']
 hashes={}
 for name,rel in [('AlphaAnthology.exe','build/collection_windows/AlphaAnthology.exe'),('AlphaNaomi.exe','build/naomi_windows/AlphaNaomi.exe'),('AlphaDreamcast.exe','build/dreamcast_windows/AlphaDreamcast.exe')]:
  p=ROOT/rel;windows(p);data=p.read_bytes();assert b'Beta 02 Patch 11'in data;payload[name]=data;hashes[name]=sha(data)
 for system,name in [('naomi','AlphaNaomi.exe'),('dreamcast','AlphaDreamcast.exe')]:
  r=json.loads((ROOT/('evidence/'+system+'_windows_build.json')).read_text());assert r['passed']and r['sha256']==hashes[name]and not r['interpreter_fallback']and not r['cpu_pixel_rasterizer']and not r['cpu_texture_decoder']and r['application_roles']==4
 payload['READ_ME_BETA_02_PATCH_11.txt']=(ROOT/'docs/READ_ME_BETA_02_PATCH_11.txt').read_bytes()
 payload['licenses/Fonts/Barlow-OFL.txt']=(ROOT/'third_party/RecompHostKit/licenses/Barlow-OFL.txt').read_bytes()
 for p in sorted((ROOT/'evidence/menu11').iterdir()):
  if p.is_file()and p.suffix in('.png','.json','.log')and'Intermediate'not in p.name:payload['Verification/Menu_Display_11/'+p.name]=p.read_bytes()
 for system in('naomi','dreamcast'):payload['Verification/Menu_Display_11/'+system+'_windows_build.json']=(ROOT/('evidence/'+system+'_windows_build.json')).read_bytes()
 for n in payload:assert not forbidden(n),n
 assert not any('vmu'in Path(n).name.lower()and Path(n).suffix.lower()in('.bin','.vms','.vmi','.dci','.vmu')for n in payload)
 versions=dict(build['component_versions']);versions.update({n:'Beta 02 Patch 11'for n in hashes})
 for n,label in versions.items():assert label.encode()in payload[n]
 base={r['path']:r for r in build['files']};old={r['path']:r for r in patch['files']};rows=[]
 for n,b in sorted(payload.items()):
  r=dict(path=n,bytes=len(b),sha256=sha(b));base[n]=r;rows.append(dict(r,previous_sha256=old.get(n,{}).get('previous_sha256')))
 build.update(build='Alpha Anthology Beta 02 Patch 11',fresh_build=False,release_type='cumulative beta patch — completed menu and display corrections',component_versions=versions,files=[base[k]for k in sorted(base)],windows_execution_verified=False)
 patch.update(build=build['build'],component_versions=versions,files=rows,menu_display_evidence='Verification/Menu_Display_11',windows_execution_verified=False)
 output=ROOT.parent/'Alpha_Anthology_Beta_02_Patch_11_Windows_x64.zip';pending=output.with_suffix('.partial.zip')
 with zipfile.ZipFile(pending,'w',zipfile.ZIP_DEFLATED,compresslevel=6)as z:
  for n,b in sorted(payload.items()):z.writestr(n,b)
  z.writestr('BUILD_MANIFEST.json',json.dumps(build,indent=2)+'\n');z.writestr('PATCH_MANIFEST.json',json.dumps(patch,indent=2)+'\n')
 with zipfile.ZipFile(pending)as z:
  assert z.testzip()is None and len(z.namelist())==len(set(z.namelist()))
  for r in rows:assert sha(z.read(r['path']))==r['sha256']
 pending.replace(output);r=dict(passed=True,path=str(output),bytes=output.stat().st_size,sha256=sha(output.read_bytes()),members=len(payload)+2,cumulative_over_patch10=True,hyper_audio_payloads=0,owner_game_payloads=0,user_save_payloads=0,component_versions=versions,player_hashes=hashes,windows_execution_verified=False)
 (ROOT/'evidence/beta02_patch11_package.json').write_text(json.dumps(r,indent=2)+'\n');print(json.dumps(r,indent=2))
if __name__=='__main__':main()
