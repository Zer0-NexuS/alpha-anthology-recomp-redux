#!/usr/bin/env python3
"""Verified complete source/cache delta over immutable Source121 revision0."""
import hashlib,json,zipfile
from pathlib import Path
from pack_source import ROOT,include
def sha(p):
 with p.open('rb')as f:return hashlib.file_digest(f,'sha256').hexdigest()
def main():
 parent=ROOT.parent/'Alpha_Anthology_Source_Cache_121_Working.zip'
 assert sha(parent)=='eb6043ce0b2ddd8f8adb2793fc4e026069223953754b2c19c688e9e9b1db245b'
 with zipfile.ZipFile(parent)as z:previous={r['path']:r for r in json.loads(z.read('Alpha_Anthology/CHECKPOINT_MANIFEST.json'))}
 selected={p.relative_to(ROOT).as_posix():p for p in sorted(ROOT.rglob('*'))if p.is_file()and include(p)}
 rows=[dict(path=n,bytes=p.stat().st_size,sha256=sha(p))for n,p in sorted(selected.items())]
 changed=[r for r in rows if previous.get(r['path'],{}).get('sha256')!=r['sha256']]
 deleted=sorted(previous.keys()-selected.keys());assert not deleted
 metadata=dict(checkpoint=122,working_not_release=True,parent_library_file_id='private backup reference',parent_version=0,parent_sha256=sha(parent),changed_files=len(changed),deleted_paths=deleted,shipping_build=False,current_status='docs/PATCH15_CHECKPOINT_122.md',naomi_windows_fps_confirmed=False,publicity_options_implemented=False)
 output=ROOT.parent/'Alpha_Anthology_Source_Cache_122_Working.zip';pending=output.with_suffix('.partial.zip')
 with zipfile.ZipFile(pending,'w',zipfile.ZIP_DEFLATED,compresslevel=6)as z:
  for r in changed:z.write(selected[r['path']],'Alpha_Anthology/'+r['path'])
  z.writestr('Alpha_Anthology/CHECKPOINT_MANIFEST.json',json.dumps(rows,indent=2)+'\n');z.writestr('Alpha_Anthology/CHECKPOINT_122.json',json.dumps(metadata,indent=2)+'\n')
 with zipfile.ZipFile(pending)as z:
  assert z.testzip()is None
  for r in changed:
   b=z.read('Alpha_Anthology/'+r['path']);assert len(b)==r['bytes']and hashlib.sha256(b).hexdigest()==r['sha256']
 union=dict(previous);union.update({r['path']:r for r in changed});assert union=={r['path']:r for r in rows}
 pending.replace(output);print(json.dumps(dict(path=str(output),bytes=output.stat().st_size,sha256=sha(output),restored_union_verified=True,**metadata),indent=2))
if __name__=='__main__':main()
