#!/usr/bin/env python3
"""Apply the verified quote correction to the sealed Windows Update 15."""
from pathlib import Path
import hashlib,json,zipfile
ROOT=Path(__file__).resolve().parents[1]
def sha(b):return hashlib.sha256(b).hexdigest()
def main():
    base=ROOT.parent/'Saturn_Mednafen_GPU_Update_15.zip'
    base_sha='4d8e503ee72be5c1b047751a493dac12bcd69e7829fcf287acb2d205de76e58d'
    assert sha(base.read_bytes())==base_sha
    with zipfile.ZipFile(base)as z:
        assert z.testzip()is None
        files={n:z.read(n)for n in z.namelist()}
    old=json.loads(files.pop('UPDATE_MANIFEST.json'))
    assert old['diagnostic_number']==20 and old['update_number']==15
    for row in old['files']:
        assert len(files[row['path']])==row['bytes']and sha(files[row['path']])==row['sha256']
    proof=json.loads((ROOT/'evidence/saturn_quote_update16.json').read_text())
    assert proof['passed']and len(proof['quote_cases'])==6 and len(proof['unrelated_cases'])==13
    for p,h in proof['sources'].items():assert sha((ROOT/p).read_bytes())==h,p
    assert sha((ROOT/'build/saturn_windows_mednafen/BUILD_INPUTS.json').read_bytes())==proof['build_input_record_sha256']
    build=json.loads((ROOT/'evidence/saturn_windows_build.json').read_text());binary=(ROOT/build['binary']).read_bytes()
    assert sha(binary)==build['sha256']and build['windows_x64']and build['gui_subsystem']
    assert build['cpu_rasterizer_absent']and build['direct3d11_hardware_required']and not build['software_gpu_fallback']
    assert b'Saturn-Mednafen-D3D-diagnostic-21'in binary and b'Saturn GPU Update 16'in binary
    for name in ('vdp1','vdp2','presentation','restore_canvas'):
        shader=(ROOT/f'cache/saturn/shaders/{name}.cso').read_bytes()
        assert shader in binary and shader in files['AlphaSaturn.exe']
    files.pop('AlphaSaturn_GPU_Update15.exe')
    for n in ('AlphaSaturn.exe','AlphaSaturn_GPU_Test.exe','AlphaSaturn_GPU_Update16.exe'):files[n]=binary
    text=files['READ_ME.txt'].decode().replace('GPU UPDATE 15 / DIAGNOSTIC 20','GPU UPDATE 16 / DIAGNOSTIC 21').replace('AlphaSaturn_GPU_Update15.exe','AlphaSaturn_GPU_Update16.exe').replace('identify\nUpdate 15','identify\nUpdate 16')
    text+='''\nADDITIONAL UPDATE 16 CORRECTION\nA controller-driven Arcade Gen win exposed a relocated caption atlas and\na two-column right ticker. The complete scrolling banner groups now move\ntogether, and the caption ends before the full ticker. Tile identities\nreplace character-specific graphics addresses. Six English/Japanese quote\nframes and 13 unrelated scenes checked in both formats; 4:3 is unchanged.\nThis inherits the sealed Update 15 correction package. Its earlier proof\nrecords are historical and are not relabelled as fresh Windows GPU tests.\nGen stage music and the special Akuma entry still require the affected\nroute and Windows GPU capture. They are not declared resolved.\n'''
    files['READ_ME.txt']=text.encode()
    files['verification/Quote_Gen_Corrected.png']=(ROOT/'reference/review/update15/Quote_Gen_Corrected.png').read_bytes()
    manifest=dict(update_number=16,diagnostic_number=21,completed_collection_build=False,
                  inherited_verified_update=dict(number=15,sha256=base_sha,checks=old['checks']),
                  current_quote_regression_sha256=sha((ROOT/'evidence/saturn_quote_update16.json').read_bytes()),
                  current_compiled_inputs_changed=proof['compiled_inputs_changed'],
                  windows_hardware_execution_verified=False,windows_visual_confirmation_pending=True,
                  cpu_backend=build['cpu_translation_granularity'],software_rasterizer=False,
                  firmware_included=False,game_files_included=False,hyper_music_included=False,
                  files=[dict(path=n,bytes=len(b),sha256=sha(b))for n,b in files.items()])
    files['UPDATE_MANIFEST.json']=(json.dumps(manifest,indent=2)+'\n').encode()
    output=ROOT.parent/'Saturn_Mednafen_GPU_Update_16.zip';pending=output.with_suffix('.partial.zip')
    with zipfile.ZipFile(pending,'w',zipfile.ZIP_DEFLATED,compresslevel=6)as z:
        for n,b in files.items():z.writestr(n,b)
    with zipfile.ZipFile(pending)as z:
        assert z.testzip()is None and set(z.namelist())==set(files)
        assert all(z.read(n)==b for n,b in files.items())
    pending.replace(output)
    result=dict(path=str(output),bytes=output.stat().st_size,sha256=sha(output.read_bytes()),
                crc_and_payloads_verified=True,completed_build=False)
    (ROOT/'evidence/saturn_gpu_diagnostic_package.json').write_text(json.dumps(result,indent=2)+'\n')
    print(json.dumps(result,indent=2))
if __name__=='__main__':main()
