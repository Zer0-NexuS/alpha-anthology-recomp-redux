#!/usr/bin/env python3
"""Package sequentially verified regressions over immutable cumulative Patch11."""
import hashlib,json,struct,zipfile
from pathlib import Path
from package_beta_patch import forbidden,windows
ROOT=Path(__file__).resolve().parents[1]
def sha(b):return hashlib.sha256(b).hexdigest()
def main():
    previous=ROOT.parent/'Alpha_Anthology_Beta_02_Patch_11_Windows_x64.zip'
    assert sha(previous.read_bytes())=='5ffd22a70b7b0f8c1f43d2f73119b4f398813d5363853cb3a6c43a637e617964'
    with zipfile.ZipFile(previous)as z:
        assert z.testzip()is None;payload={n:z.read(n)for n in z.namelist()if n not in ['BUILD_MANIFEST.json','PATCH_MANIFEST.json']}
        build=json.loads(z.read('BUILD_MANIFEST.json'));patch=json.loads(z.read('PATCH_MANIFEST.json'))
        for r in patch['files']:assert sha(payload[r['path']])==r['sha256']and len(payload[r['path']])==r['bytes']
    for n in ['World_Tour_Navigation','MAX_Exit','NAOMI_Callback_Tail','NAOMI_Pacing']:
        assert json.loads((ROOT/'evidence/menu12'/f'{n}_Verification.json').read_text())['passed']
    players={}
    for name,folder in [('AlphaAnthology.exe','collection_windows'),('AlphaMax.exe','max_windows'),('AlphaNaomi.exe','naomi_windows'),('AlphaDreamcast.exe','dreamcast_windows')]:
        p=ROOT/'build'/folder/name;windows(p);data=p.read_bytes();pe=struct.unpack_from('<I',data,0x3c)[0]
        assert b'Beta 02 Patch 12'in data and struct.unpack_from('<H',data,pe+24+68)[0]==2
        payload[name]=data;players[name]=sha(data)
    maxproof=json.loads((ROOT/'evidence/menu12/MAX_Exit_Verification.json').read_text())
    assert players['AlphaMax.exe']==maxproof['max_executable_sha256']and players['AlphaAnthology.exe']==maxproof['selector_executable_sha256']
    for platform,name in [('naomi','AlphaNaomi.exe'),('dreamcast','AlphaDreamcast.exe')]:
        proof=json.loads((ROOT/f'evidence/{platform}_windows_build.json').read_text());assert proof['passed']and proof['sha256']==players[name]
        assert proof['application_roles']==4 and not any(proof[k]for k in ['interpreter_fallback','cpu_texture_decoder','cpu_pixel_rasterizer'])
    payload['READ_ME_BETA_02_PATCH_12.txt']=(ROOT/'docs/READ_ME_BETA_02_PATCH_12.txt').read_bytes()
    for p in sorted((ROOT/'evidence/menu12').iterdir()):
        if p.is_file()and p.suffix in ['.png','.json','.log']:payload['Verification/Regression_12/'+p.name]=p.read_bytes()
    for platform in ['naomi','dreamcast']:payload[f'Verification/Regression_12/{platform}_windows_build.json']=(ROOT/f'evidence/{platform}_windows_build.json').read_bytes()
    assert all(not forbidden(n)for n in payload)
    assert not any('vmu'in Path(n).name.lower()and Path(n).suffix.lower()in ['.bin','.vms','.vmi','.dci','.vmu']for n in payload)
    versions=dict(build['component_versions']);versions.update({n:'Beta 02 Patch 12'for n in players})
    for n,label in versions.items():assert label.encode()in payload[n]
    baseline={r['path']:r for r in build['files']};old={r['path']:r for r in patch['files']};rows=[]
    for n,data in sorted(payload.items()):
        row=dict(path=n,bytes=len(data),sha256=sha(data));baseline[n]=row;rows.append(dict(row,previous_sha256=old.get(n,{}).get('previous_sha256')))
    build.update(build='Alpha Anthology Beta 02 Patch 12',fresh_build=False,release_type='cumulative beta patch — World Tour, MAX return/console, NAOMI callback and pacing corrections',component_versions=versions,files=[baseline[k]for k in sorted(baseline)],windows_execution_verified=False)
    patch.update(build=build['build'],component_versions=versions,files=rows,regression_evidence='Verification/Regression_12',windows_execution_verified=False)
    output=ROOT.parent/'Alpha_Anthology_Beta_02_Patch_12_Windows_x64.zip';pending=output.with_suffix('.partial.zip')
    with zipfile.ZipFile(pending,'w',zipfile.ZIP_DEFLATED,compresslevel=6)as z:
        for n,data in sorted(payload.items()):z.writestr(n,data)
        z.writestr('BUILD_MANIFEST.json',json.dumps(build,indent=2)+'\n');z.writestr('PATCH_MANIFEST.json',json.dumps(patch,indent=2)+'\n')
    with zipfile.ZipFile(pending)as z:
        assert z.testzip()is None and len(z.namelist())==len(set(z.namelist()))
        for r in rows:assert sha(z.read(r['path']))==r['sha256']
    pending.replace(output);report=dict(passed=True,path=str(output),bytes=output.stat().st_size,sha256=sha(output.read_bytes()),members=len(payload)+2,
        cumulative_over_patch11=True,hyper_audio_payloads=0,owner_game_payloads=0,user_save_payloads=0,component_versions=versions,player_hashes=players,windows_execution_verified=False)
    (ROOT/'evidence/beta02_patch12_package.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
if __name__=='__main__':main()
