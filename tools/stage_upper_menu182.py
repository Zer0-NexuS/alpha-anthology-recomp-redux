"""Stage checked Upper native menu assets for private frontend verification."""
import hashlib,json,shutil
from pathlib import Path
from verified_module import ROOT

def main():
 source=ROOT/'cache/menu/native-options';dest=ROOT/'build/runtime/menu/native-options'
 color=json.loads((ROOT/'reference/original_upper_color182.json').read_text());frames=json.loads((ROOT/'reference/original_upper_frame_data182.json').read_text())
 rows=[{'name':'upper.module','bytes':8061312,'sha256':'da459df4a2fe73b4ad12253938ba10b0b1c4e8710a167566cb78423833491c8d'},{'name':'upper-frames.bin','bytes':frames['bytes'],'sha256':frames['sha256']},*color['outputs']]
 for r in rows:
  p=source/r['name'];data=p.read_bytes();assert len(data)==r['bytes']and hashlib.sha256(data).hexdigest()==r['sha256'],r['name']
  target=dest/r['name'];target.parent.mkdir(parents=True,exist_ok=True);pending=target.with_suffix(target.suffix+'.partial');pending.write_bytes(data);assert pending.read_bytes()==data;pending.replace(target)
 proof={'files':rows,'scope':'Own Upper checked resources staged to private runtime; other title assets unchanged','every_staged_byte_verified':True};(ROOT/'evidence/upper182/Runtime_Menu_Staging.json').write_text(json.dumps(proof,indent=2)+'\n');print('Staged',len(rows),'verified original Upper menu files')
if __name__=='__main__':main()
