#!/usr/bin/env python3
"""Save a small verified patch over an existing durable cumulative checkpoint."""
import argparse
import hashlib
import json
from pathlib import Path
import zipfile
from pack_source import ROOT,include
def digest(path):
    with path.open('rb') as stream:return hashlib.file_digest(stream,'sha256').hexdigest()
def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--anchor',type=Path,required=True);p.add_argument('--anchor-sha256',required=True)
    p.add_argument('--anchor-library-id',required=True);p.add_argument('--checkpoint',type=int,required=True)
    p.add_argument('--output',type=Path,required=True)
    p.add_argument('--exclude-prefix',action='append',default=[],help='Omit new in-progress diagnostics; retained anchor files cannot be excluded')
    a=p.parse_args()
    anchor=a.anchor.resolve();output=a.output.resolve()
    if output.is_relative_to(ROOT) or output==anchor:raise SystemExit('Use a separate archive outside the source tree')
    if digest(anchor)!=a.anchor_sha256:raise SystemExit('Durable checkpoint fingerprint changed')
    with zipfile.ZipFile(anchor) as z:
        prior={r['path']:r for r in json.loads(z.read('Alpha_Anthology/CHECKPOINT_MANIFEST.json'))}
        base=json.loads(z.read('BASE_SOURCE.json'))
    excluded=[s.rstrip('/')+'/' for s in a.exclude_prefix]
    if any(s.startswith('/') or '..' in Path(s).parts for s in excluded):raise SystemExit('Exclusions must be relative paths')
    if any(any(s.startswith(prefix) for prefix in excluded) for s in prior):raise SystemExit('An exclusion cannot omit retained anchor files')
    selected=[(f,f.relative_to(ROOT).as_posix()) for f in sorted(ROOT.rglob('*')) if f.is_file() and include(f) and not any(f.relative_to(ROOT).as_posix().startswith(prefix) for prefix in excluded)]
    manifest=[dict(path=rel,bytes=f.stat().st_size,sha256=digest(f)) for f,rel in selected]
    current={r['path']:r for r in manifest}
    if set(prior)-set(current):raise SystemExit('An extraction patch cannot remove retained files')
    changed={r['path']:r for r in manifest if prior.get(r['path'])!=r}
    # A patch may itself be the anchor. Carry every dependency, rather than
    # claiming that an incremental anchor is a cumulative source archive.
    required=list(base.get('required_source_archives',[]))
    if not required:
        required=[dict(kind='master',checkpoint=base['base_master_version'],filename='Alpha_Anthology_Master_Source.zip',sha256=base['base_master_sha256'],library_file_id=base['base_master_library_file_id'])]
        if 'anchor_checkpoint' in base:
            required.append(dict(kind='source',checkpoint=base['anchor_checkpoint'],filename=base['anchor_filename'],sha256=base['anchor_sha256'],library_file_id=base['anchor_library_file_id']))
    required.append(dict(kind='source',checkpoint=base['source_checkpoint'],filename=anchor.name,sha256=a.anchor_sha256,library_file_id=a.anchor_library_id))
    record=dict(source_checkpoint=a.checkpoint,base_master_version=base['base_master_version'],
        base_master_sha256=base['base_master_sha256'],base_master_library_file_id=base['base_master_library_file_id'],
        anchor_checkpoint=base['source_checkpoint'],anchor_filename=anchor.name,anchor_sha256=a.anchor_sha256,
        anchor_library_file_id=a.anchor_library_id,changed_files=list(changed.values()),full_source_files=len(manifest),
        deleted_files=[],required_source_archives=required,playable_game_build=False,excluded_new_diagnostic_prefixes=excluded)
    pending=output.with_suffix('.partial.zip')
    with zipfile.ZipFile(pending,'w',zipfile.ZIP_DEFLATED,compresslevel=6) as z:
        for f,rel in selected:
            if rel in changed:z.writestr('Alpha_Anthology/'+rel,f.read_bytes())
        z.writestr('BASE_SOURCE.json',json.dumps(record,indent=2)+'\n')
        chain=' -> '.join(r['filename'] for r in required)+f' -> {output.name}'
        z.writestr('RESTORE_SOURCE.txt',f"Extract this complete chain into the same parent folder, in order:\n{chain}\nOnly this listed chain is required. This is source/cache recovery, not a playable Windows build.\n")
        z.writestr('Alpha_Anthology/CHECKPOINT_MANIFEST.json',json.dumps(manifest,indent=2)+'\n')
    with zipfile.ZipFile(pending) as z:
        if z.testzip() or len(z.namelist())!=len(set(z.namelist())):raise SystemExit('ZIP CRC/member check failed')
        for rel,row in changed.items():
            data=z.read('Alpha_Anthology/'+rel)
            if len(data)!=row['bytes'] or hashlib.sha256(data).hexdigest()!=row['sha256']:raise SystemExit('Patch payload fingerprint changed')
    union=dict(prior);union.update(changed)
    if union!=current:raise SystemExit('Restored manifest union differs from current source')
    pending.replace(output)
    print(json.dumps(dict(path=str(output),bytes=output.stat().st_size,sha256=digest(output),checkpoint=a.checkpoint,
        anchor_checkpoint=base['source_checkpoint'],changed_files=len(changed),crc_verified=True,union_verified=True,playable_game_build=False),indent=2))
if __name__=='__main__':main()
