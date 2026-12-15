"""Write and verify an immutable full-manifest source/cache delta."""
import argparse,hashlib,json,zipfile
from pathlib import Path
from pack_source import ROOT,include
def sha(path):
 with Path(path).open('rb')as stream:return hashlib.file_digest(stream,'sha256').hexdigest()
def main():
 p=argparse.ArgumentParser(description=__doc__)
 p.add_argument('--number',type=int,required=True);p.add_argument('--parent',type=Path,required=True)
 p.add_argument('--parent-id',required=True);p.add_argument('--parent-sha256',required=True)
 p.add_argument('--status',required=True);a=p.parse_args()
 assert sha(a.parent)==a.parent_sha256,'Parent checkpoint identity changed'
 assert (ROOT/a.status).is_file()
 with zipfile.ZipFile(a.parent)as z:previous={r['path']:r for r in json.loads(z.read('Alpha_Anthology/CHECKPOINT_MANIFEST.json'))}
 files={f.relative_to(ROOT).as_posix():f for f in sorted(ROOT.rglob('*'))if f.is_file()and include(f)}
 rows=[dict(path=n,bytes=f.stat().st_size,sha256=sha(f))for n,f in sorted(files.items())]
 changed=[r for r in rows if previous.get(r['path'],{}).get('sha256')!=r['sha256']]
 deleted=sorted(previous.keys()-files.keys());assert not deleted,'Checkpoint deletion needs an explicit restore policy'
 metadata=dict(checkpoint=a.number,working_not_release=True,parent_library_file_id=a.parent_id,parent_version=0,parent_sha256=a.parent_sha256,changed_files=len(changed),deleted_paths=deleted,current_status=a.status)
 output=ROOT.parent/f'Alpha_Anthology_Source_Cache_{a.number}_Working.zip';assert not output.exists(),'Saved checkpoints are immutable'
 pending=output.with_suffix('.partial.zip')
 with zipfile.ZipFile(pending,'w',zipfile.ZIP_DEFLATED,compresslevel=6)as z:
  for r in changed:z.write(files[r['path']],'Alpha_Anthology/'+r['path'])
  z.writestr('Alpha_Anthology/CHECKPOINT_MANIFEST.json',json.dumps(rows,indent=2)+'\n')
  z.writestr(f'Alpha_Anthology/CHECKPOINT_{a.number}.json',json.dumps(metadata,indent=2)+'\n')
 with zipfile.ZipFile(pending)as z:
  assert z.testzip()is None
  for r in changed:
   b=z.read('Alpha_Anthology/'+r['path']);assert len(b)==r['bytes']and hashlib.sha256(b).hexdigest()==r['sha256']
 union=dict(previous);union.update({r['path']:r for r in changed});assert union=={r['path']:r for r in rows}
 pending.replace(output)
 print(json.dumps(dict(path=str(output),bytes=output.stat().st_size,sha256=sha(output),source_files=len(rows),restored_union_verified=True,**metadata),indent=2))
if __name__=='__main__':main()
