"""Release gate for the cumulative Windows19 beta; no timestamp-based authority."""
import argparse,hashlib,json,struct,subprocess,zipfile
from pathlib import Path
from build_cache_guard import verify_link
ROOT=Path(__file__).resolve().parents[1]
PARENT_SHA='a09fa7d268a0faea49302d1789b6045e3ecffdc521481ed05479a9db15126ebb'
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def main():
 p=argparse.ArgumentParser();p.add_argument('--parent',type=Path,required=True);a=p.parse_args();assert sha(a.parent)==PARENT_SHA
 for tool in ['precompile_saturn_shaders.py','precompile_max_shaders.py']:subprocess.run(['python3',str(ROOT/'tools'/tool),'--check'],check=True)
 subprocess.run(['python3',str(ROOT/'tools/check_publicity_shader_bindings.py'),'--binary',str(ROOT/'build/publicity_windows/AlphaPublicity.exe')],check=True)
 for path in ['evidence/publicity22/Projection_Verification.json','evidence/publicity23/Meter_Verification.json','evidence/publicity23/Final_4_3_Verification.json','evidence/publicity23/Shader_Stale_Content_Checks.json','evidence/saturn_ism24/Verification.json']:
  assert json.loads((ROOT/path).read_text())['passed'],path
 protected=0
 for path,key in [('evidence/max18/Accepted_Patch17_Protection.json','files'),('evidence/max18/Motion_Verification.json','source_bindings')]:
  for row in json.loads((ROOT/path).read_text())[key]:assert sha(ROOT/row['path'])==row['sha256'];protected+=1
 players={}
 for name,folder in [('AlphaAnthology.exe','collection_windows'),('AlphaSaturn.exe','saturn_windows'),('AlphaPublicity.exe','publicity_windows')]:
  path=ROOT/'build'/folder/name;receipt=verify_link(path);data=path.read_bytes();offset=struct.unpack_from('<I',data,60)[0]
  assert data[:2]==b'MZ'and data[offset:offset+6]==b'PE\0\0d\x86'and struct.unpack_from('<H',data,offset+24+68)[0]==2
  assert struct.unpack_from('<I',data,offset+8)[0]==0 and b'Beta 02 Patch 19'in data
  players[name]=dict(bytes=len(data),sha256=sha(path),content_bound_link_receipt_sha256=sha(path.with_suffix('.build.json')),objects=receipt['objects'],windows_x64_gui=True)
 assert players['AlphaSaturn.exe']['sha256']=='68b90fff924874abc7cab05ef17aa294caf541d6fe399492f628e03353eba229'
 with zipfile.ZipFile(a.parent)as z:
  assert z.testzip()is None
  unchanged={name:hashlib.sha256(z.read(name)).hexdigest()for name in ['AlphaMax.exe','AlphaNaomi.exe','AlphaDreamcast.exe']}
  manifest=json.loads(z.read('BUILD_MANIFEST.json'));dll=next(r for r in manifest['files']if r['path']=='SDL3.dll')
  assert sha(ROOT/'third_party/RecompHostKit/vendor/windows/bin/SDL3.dll')==dll['sha256']
 assert unchanged['AlphaMax.exe']=='beabf0727f2fd16497a4121d7ba1c3d6ee6452fa20e30377da3ed0c53c516f06'
 report=dict(passed=True,players=players,accepted_parent_sha256=PARENT_SHA,unchanged_parent_components=unchanged,unchanged_base_dependencies={'SDL3.dll':dll['sha256']},protected_max_source_bindings=protected,game_rates_hz=dict(collection=59.637405,saturn=59.637405,max=59.637405,cp_changer=59.6294,naomi=60,dreamcast=60),source132_background_completion_withdrawn=True,cp_missing_scenery_corrected_and_both_corners_checked=True,cp_meter_gpu_reference_frames=90,cp_meter_complete_strip_translations=180,saturn_map_timer_candidate=True,saturn_windows_map_hitch_retest_pending=True,windows_execution_measured=False,all_changed_executables_content_verified=True)
 (ROOT/'evidence/beta02_patch19_release.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
if __name__=='__main__':main()
