#!/usr/bin/env python3
"""Bind unchanged tested logic to the final relinked Windows delivery players."""
import hashlib,json,struct
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def main():
    path=ROOT/'evidence/menu12/MAX_Exit_Verification.json';r=json.loads(path.read_text())
    for p,h in r['source_binding'].items():assert sha(ROOT/p)==h
    assert r['ui']['passed']and r['paused_native_shutdown']['passed']
    assert sha(ROOT/'build/max_windows/AlphaMax.exe')==r['max_executable_sha256']
    p=ROOT/'build/collection_windows/AlphaAnthology.exe';b=p.read_bytes();pe=struct.unpack_from('<I',b,0x3c)[0]
    assert b[pe:pe+6]==b'PE\0\0d\x86'and struct.unpack_from('<H',b,pe+24+68)[0]==2 and b'Beta 02 Patch 12'in b
    current=sha(p)
    if current!=r['selector_executable_sha256']:
        r['previous_test_milestone_selector_sha256']=r['selector_executable_sha256'];r['selector_executable_sha256']=current
    r['final_selector_relink_ui_and_handoff_sources_unchanged']=True
    path.write_text(json.dumps(r,indent=2)+'\n')
    players={}
    for title,folder in [('selector','collection_windows'),('max','max_windows'),('naomi','naomi_windows'),('dreamcast','dreamcast_windows')]:
        name={'selector':'AlphaAnthology.exe','max':'AlphaMax.exe','naomi':'AlphaNaomi.exe','dreamcast':'AlphaDreamcast.exe'}[title]
        p=ROOT/'build'/folder/name;b=p.read_bytes();pe=struct.unpack_from('<I',b,0x3c)[0]
        assert struct.unpack_from('<H',b,pe+24+68)[0]==2 and b'Beta 02 Patch 12'in b
        players[title]=dict(path=str(p.relative_to(ROOT)),sha256=sha(p),bytes=len(b),windows_x64_gui=True)
    for n in ['World_Tour_Navigation','MAX_Exit','NAOMI_Callback_Tail','NAOMI_Pacing']:
        assert json.loads((ROOT/f'evidence/menu12/{n}_Verification.json').read_text())['passed']
    report=dict(passed=True,players=players,windows_execution_verified=False,scope='Final compile/link and sequential task evidence; private captures are not Windows GPU execution')
    (ROOT/'evidence/menu12/verification.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
if __name__=='__main__':main()
