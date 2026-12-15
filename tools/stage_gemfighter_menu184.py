"""Stage verified own Gem Fighter native-menu resources for private frontend checks."""
import hashlib,json
from verified_module import ROOT

def main():
    source=ROOT/'cache/menu/native-options';dest=ROOT/'build/runtime/menu/native-options'
    color=json.loads((ROOT/'reference/original_gemfighter_color184.json').read_text())
    rows=[{'name':'gemfighter.module','bytes':4570880,'sha256':color['module_sha256']},*color['outputs']]
    for r in rows:
        data=(source/r['name']).read_bytes()
        assert len(data)==r['bytes']and hashlib.sha256(data).hexdigest()==r['sha256'],r['name']
        target=dest/r['name'];target.parent.mkdir(parents=True,exist_ok=True)
        pending=target.with_suffix(target.suffix+'.partial');pending.write_bytes(data)
        assert pending.read_bytes()==data;pending.replace(target)
    proof={'files':rows,'scope':'Own Gem Fighter module and original sprite masks only; existing other resources retained','every_staged_byte_verified':True}
    (ROOT/'evidence/gemfighter184/Runtime_Menu_Staging.json').write_text(json.dumps(proof,indent=2)+'\n')
    print('Staged',len(rows),'verified own Gem Fighter menu files')
if __name__=='__main__':main()
