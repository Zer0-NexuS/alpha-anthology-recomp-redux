#!/usr/bin/env python3
"""Save one verified cumulative source/cache overlay over an exact master ZIP."""
import argparse
import hashlib
import json
from pathlib import Path
import zipfile

from pack_source import ROOT, include


def digest(path):
    with path.open('rb') as stream:
        return hashlib.file_digest(stream, 'sha256').hexdigest()


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--base', type=Path, required=True)
    p.add_argument('--base-version', type=int)
    p.add_argument('--base-sha256', required=True)
    parent = p.add_mutually_exclusive_group(required=True)
    parent.add_argument('--base-library-id')
    parent.add_argument('--base-drive-id')
    p.add_argument('--base-drive-url')
    p.add_argument('--base-kind', choices=['master','checkpoint'], default='master')
    p.add_argument('--base-checkpoint', type=int)
    p.add_argument('--checkpoint', type=int, required=True)
    p.add_argument('--checkpoint-status',choices=['working','verified-working'],default='working')
    p.add_argument('--output', type=Path, required=True)
    args = p.parse_args()
    if args.base_library_id and args.base_version is None:
        raise ValueError('An exact Library parent version is required')
    if args.base_drive_id and (args.base_version is not None or not args.base_drive_url
            or not args.base_drive_url.startswith('https://drive.google.com/file/d/'+args.base_drive_id+'/')):
        raise ValueError('Use the observed Drive URL and checksum; do not invent a Library version for Drive')
    base, output = args.base.resolve(), args.output.resolve()
    if output == base or output.is_relative_to(ROOT):
        raise ValueError('Use a separate output outside the source tree')
    if digest(base) != args.base_sha256:
        raise ValueError('The exact durable base master is required')
    with zipfile.ZipFile(base) as archive:
        prior = {r['path']: r for r in json.loads(archive.read('Alpha_Anthology/CHECKPOINT_MANIFEST.json'))}
        base_chain = json.loads(archive.read('BASE_SOURCE.json')) if 'BASE_SOURCE.json' in archive.namelist() else None
        if base_chain is None and args.base_kind == 'checkpoint' and args.base_checkpoint:
            marker = f'Alpha_Anthology/CHECKPOINT_{args.base_checkpoint}.json'
            if marker in archive.namelist():
                checkpoint = json.loads(archive.read(marker))
                if checkpoint.get('checkpoint') != args.base_checkpoint:
                    raise ValueError('Parent checkpoint marker differs')
                base_chain = dict(source_checkpoint=args.base_checkpoint,
                                  working_checkpoint=checkpoint,
                                  dependency_resolution='Use the exact parent Library ID, version and SHA-256 in working_checkpoint; retain its prerequisites.')
    selected = [(f, f.relative_to(ROOT).as_posix()) for f in sorted(ROOT.rglob('*')) if f.is_file() and include(f)]
    manifest = [dict(path=rel, bytes=f.stat().st_size, sha256=digest(f)) for f, rel in selected]
    current = {r['path']: r for r in manifest}
    missing = sorted(set(prior) - set(current))
    if missing:
        raise ValueError('An extraction-only cache cannot remove base files: ' + ', '.join(missing))
    changed = {r['path']: r for r in manifest if prior.get(r['path']) != r}
    record = dict(source_checkpoint=args.checkpoint, checkpoint_status=args.checkpoint_status,
                  base_master_version=args.base_version,
                  base_master_sha256=args.base_sha256, base_master_library_file_id=args.base_library_id,
                  changed_files=list(changed.values()), full_source_files=len(manifest), deleted_files=[])
    if args.base_drive_id:
        record.pop('base_master_library_file_id')
        record.update(base_provider='google_drive',base_drive_file_id=args.base_drive_id,
                      base_drive_url=args.base_drive_url,
                      parent_revision_identity='Immutable snapshot identified by filename, provider ID, size and SHA-256')
    if args.base_kind == 'checkpoint':
        if not args.base_checkpoint or not base_chain or base_chain.get('source_checkpoint') != args.base_checkpoint:
            raise ValueError('The selected source checkpoint and restore chain must match')
        record.update(base_kind='checkpoint',base_source_checkpoint=args.base_checkpoint,
                      base_name=base.name,base_dependency=base_chain)
    output.parent.mkdir(parents=True, exist_ok=True)
    pending = output.with_suffix('.partial.zip')
    with zipfile.ZipFile(pending, 'w', zipfile.ZIP_DEFLATED, compresslevel=6, allowZip64=True) as archive:
        for path, rel in selected:
            if rel in changed:
                archive.writestr('Alpha_Anthology/' + rel, path.read_bytes())
        archive.writestr('BASE_SOURCE.json', json.dumps(record, indent=2) + '\n')
        archive.writestr('RESTORE_SOURCE.txt',
            (f'Restore {base.name}, including its exact prerequisites, then extract this cache into the same parent folder.\n'
             if args.base_kind=='checkpoint' else f'Extract master source version {args.base_version}, then this cache into the same parent folder.\n')+
            'This is a source/cache checkpoint, not a playable build. Exact prerequisites are recorded in BASE_SOURCE.json.\n')
        archive.writestr('Alpha_Anthology/CHECKPOINT_MANIFEST.json', json.dumps(manifest, indent=2) + '\n')
    with zipfile.ZipFile(pending) as archive:
        if archive.testzip() or len(archive.namelist()) != len(set(archive.namelist())):
            raise ValueError('Cache CRC/member verification failed')
        if len(archive.namelist()) != len(changed) + 3:
            raise ValueError('Unexpected cache payload')
        for rel, row in changed.items():
            data = archive.read('Alpha_Anthology/' + rel)
            if len(data) != row['bytes'] or hashlib.sha256(data).hexdigest() != row['sha256']:
                raise ValueError('Changed payload differs: ' + rel)
        for rel, row in current.items():
            if (changed.get(rel) or prior.get(rel)) != row:
                raise ValueError('Base/cache union differs: ' + rel)
    if pending.stat().st_size > 512 << 20:
        raise ValueError('Source cache exceeds the transfer limit')
    pending.replace(output)
    print(json.dumps(dict(path=str(output), bytes=output.stat().st_size, sha256=digest(output),
        source_checkpoint=args.checkpoint, base_master_version=args.base_version,
        changed_files=len(changed), full_source_files=len(manifest), crc_verified=True,
        union_verified=True, playable_game_build=False), indent=2))


if __name__ == '__main__':
    main()
