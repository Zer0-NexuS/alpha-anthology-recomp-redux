#!/usr/bin/env python3
"""Save a source-only working delta over final Source118 revision3."""
import hashlib,json,zipfile
from pathlib import Path
from pack_source import ROOT,include
def sha(path):
 with path.open('rb')as stream:return hashlib.file_digest(stream,'sha256').hexdigest()
def main():
 parent=ROOT.parent/'Alpha_Anthology_Source_Cache_118_Working.zip'
 assert sha(parent)=='757797e2d935a99c81d966f93ce509e1c68a7d7a5d665b1ed9d1c918dabf43c6'
 with zipfile.ZipFile(parent)as z:previous={r['path']:r for r in json.loads(z.read('Alpha_Anthology/CHECKPOINT_MANIFEST.json'))}
 selected={p.relative_to(ROOT).as_posix():p for p in sorted(ROOT.rglob('*'))if p.is_file()and include(p)}
 rows=[dict(path=name,bytes=p.stat().st_size,sha256=sha(p))for name,p in sorted(selected.items())]
 changed=[r for r in rows if previous.get(r['path'],{}).get('sha256')!=r['sha256']]
 metadata=dict(checkpoint=119,working_not_release=True,parent_library_file_id='private backup reference',parent_version=3,parent_sha256=sha(parent),changed_files=len(changed),deleted_paths=sorted(previous.keys()-selected.keys()),shipping_build=False,current_status='docs/REGRESSION_CHECKPOINT_119.md')
 output=ROOT.parent/'Alpha_Anthology_Source_Cache_119_Working.zip';pending=output.with_suffix('.partial.zip')
 with zipfile.ZipFile(pending,'w',zipfile.ZIP_DEFLATED,compresslevel=6)as z:
  for r in changed:z.write(selected[r['path']],'Alpha_Anthology/'+r['path'])
  z.writestr('Alpha_Anthology/CHECKPOINT_MANIFEST.json',json.dumps(rows,indent=2)+'\n')
  z.writestr('Alpha_Anthology/CHECKPOINT_119.json',json.dumps(metadata,indent=2)+'\n')
 with zipfile.ZipFile(pending)as z:
  assert z.testzip()is None
  for r in changed:
   data=z.read('Alpha_Anthology/'+r['path']);assert hashlib.sha256(data).hexdigest()==r['sha256']and len(data)==r['bytes']
 pending.replace(output);print(json.dumps(dict(path=str(output),bytes=output.stat().st_size,sha256=sha(output),**metadata),indent=2))
if __name__=='__main__':main()
