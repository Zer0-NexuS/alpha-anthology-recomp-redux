#!/usr/bin/env python3
"""Verify all files in a clean Windows release against its current inventory."""

import argparse
from hashlib import file_digest
import json
from pathlib import Path, PurePosixPath

ROOT = Path(__file__).resolve().parents[1]
CONTRACT = ROOT/'reference/rc123_release_contract.json'


def sha(path):
    with path.open('rb') as stream:
        return file_digest(stream, 'sha256').hexdigest()


def checked_paths(rows):
    paths = {}
    windows_paths = set()
    for row in rows:
        name = row['path']
        path = PurePosixPath(name)
        if (not path.parts or path.is_absolute() or path.as_posix() != name
                or '..' in path.parts or '\\' in name or ':' in name
                or name.casefold() in windows_paths):
            raise ValueError('Invalid or duplicate Windows release path ' + name)
        paths[name] = row
        windows_paths.add(name.casefold())
    return paths


def verify_players(install, contract=CONTRACT):
    record = json.loads(contract.read_text())
    for name, digest in record['players'].items():
        path = install/name
        if not path.is_file() or path.is_symlink() or sha(path) != digest:
            raise ValueError('Release component is missing or stale ' + name)
    expected = {name.casefold() for name in record['players'] if name.lower().endswith('.exe')}
    actual = {path.relative_to(install).as_posix().casefold() for path in install.rglob('*')
              if path.is_file() and path.suffix.lower() == '.exe'}
    if actual != expected:
        raise ValueError('The installation contains a missing or unapproved executable')
    return record


def verify_install(install, manifest):
    record = json.loads(manifest.read_text())
    expected = checked_paths(record['files'])
    for row in record.get('assembled_media', []):
        if row['path'] in expected:
            raise ValueError('Assembled media duplicates an archived file')
        expected[row['path']] = row
    actual = {}
    for path in install.rglob('*'):
        if path.is_symlink():
            raise ValueError('Unexpected release symlink ' + str(path))
        if path.is_file():
            actual[path.relative_to(install).as_posix()] = path
    if set(actual) != set(expected):
        raise ValueError('Release paths differ. Missing ' + repr(sorted(expected.keys()-actual.keys()))
                         + ', extra ' + repr(sorted(actual.keys()-expected.keys())))
    for name, row in expected.items():
        path = actual[name]
        if path.stat().st_size != row['bytes'] or sha(path) != row['sha256']:
            raise ValueError('Release file is stale or damaged ' + name)
    contract = verify_players(install)
    if record['version'] != contract['version']:
        raise ValueError('Release inventory identifies a different version')
    return len(actual)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--install', type=Path, required=True)
    parser.add_argument('--manifest', type=Path, required=True)
    args = parser.parse_args()
    count = verify_install(args.install.resolve(), args.manifest.resolve())
    print(f'Verified {count} current release files. Zero extra files and zero stale digests.')


if __name__ == '__main__':
    main()
