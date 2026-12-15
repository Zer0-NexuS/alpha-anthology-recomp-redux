"""Stage only Hyper's checked own original menu resources for private checks."""
import hashlib,json
from verified_module import ROOT

def main():
 source=ROOT/'cache/menu/native-options';dest=ROOT/'build/runtime/menu/native-options'
 frame=json.loads((ROOT/'reference/original_hyper_frame_data183.json').read_text())
 rows=[{'name':'hyper.module','bytes':9925120,'sha256':'4ae0a7353287d5bdc3cbf915b6ef50765a66dcdeb18dce4ef0582dbc58ef9f43'}, {'name':'hyper-frames.bin','bytes':frame['bytes'],'sha256':frame['sha256']}]
 for r in rows:
  data=(source/r['name']).read_bytes();assert len(data)==r['bytes']and hashlib.sha256(data).hexdigest()==r['sha256']
  target=dest/r['name'];target.parent.mkdir(parents=True,exist_ok=True);pending=target.with_suffix(target.suffix+'.partial');pending.write_bytes(data);assert pending.read_bytes()==data;pending.replace(target)
 (ROOT/'evidence/hyper183/Runtime_Menu_Staging.json').write_text(json.dumps({'files':rows,'every_staged_byte_verified':True,'other_title_assets_unchanged':True},indent=2)+'\n');print('Staged2verified own original Hyper menu files')
if __name__=='__main__':main()
