#!/usr/bin/env python3
"""Save the complete current source delta over immutable Source119 revision3."""
import hashlib,json,zipfile
from pathlib import Path
from pack_source import ROOT,include
def sha(p):
    with p.open('rb')as f:return hashlib.file_digest(f,'sha256').hexdigest()
def main():
    parent=ROOT.parent/'Alpha_Anthology_Source_Cache_119_Working.zip'
    assert sha(parent)=='a78304766225c90b371b10f1f779325c073aca3e210b1daa21ee0d92d75fcdbd'
    with zipfile.ZipFile(parent)as z:previous={r['path']:r for r in json.loads(z.read('Alpha_Anthology/CHECKPOINT_MANIFEST.json'))}
    selected={p.relative_to(ROOT).as_posix():p for p in sorted(ROOT.rglob('*'))if p.is_file()and include(p)}
    rows=[dict(path=n,bytes=p.stat().st_size,sha256=sha(p))for n,p in sorted(selected.items())]
    changed=[r for r in rows if previous.get(r['path'],{}).get('sha256')!=r['sha256']]
    metadata=dict(checkpoint=120,working_not_release=True,parent_library_file_id='private backup reference',parent_version=3,parent_sha256=sha(parent),changed_files=len(changed),deleted_paths=sorted(previous.keys()-selected.keys()),shipping_build=False,current_status='docs/ENGLISH_PERFORMANCE_CHECKPOINT_120.md')
    output=ROOT.parent/'Alpha_Anthology_Source_Cache_120_Working.zip';pending=output.with_suffix('.partial.zip')
    with zipfile.ZipFile(pending,'w',zipfile.ZIP_DEFLATED,compresslevel=6)as z:
        for r in changed:z.write(selected[r['path']],'Alpha_Anthology/'+r['path'])
        z.writestr('Alpha_Anthology/CHECKPOINT_MANIFEST.json',json.dumps(rows,indent=2)+'\n');z.writestr('Alpha_Anthology/CHECKPOINT_120.json',json.dumps(metadata,indent=2)+'\n')
    with zipfile.ZipFile(pending)as z:
        assert z.testzip()is None
        for r in changed:
            b=z.read('Alpha_Anthology/'+r['path']);assert len(b)==r['bytes']and hashlib.sha256(b).hexdigest()==r['sha256']
    pending.replace(output);print(json.dumps(dict(path=str(output),bytes=output.stat().st_size,sha256=sha(output),**metadata),indent=2))
if __name__=='__main__':main()
