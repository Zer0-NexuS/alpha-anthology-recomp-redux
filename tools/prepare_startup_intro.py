"""Install the verified v1.3 1080p startup video into the local menu cache."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import shutil
from tempfile import NamedTemporaryFile

ROOT = Path(__file__).resolve().parents[1]
INTRO_NAME = 'SFAA-Intro.mp4'
INTRO_BYTES = 18439220
INTRO_SHA256 = '3b5c72d6ec6b10b009cebb3f7b9b068c222acb4501015041cde898d5a542a91a'


def verify(path):
    path = Path(path)
    if not path.is_file() or path.stat().st_size != INTRO_BYTES:
        raise ValueError(f'Missing or incorrectly sized v1.3 intro at {path}')
    with path.open('rb') as stream:
        actual = hashlib.file_digest(stream, 'sha256').hexdigest()
    if actual != INTRO_SHA256:
        raise ValueError(f'Incorrect v1.3 intro checksum at {path}')
    return {'path': str(path), 'bytes': INTRO_BYTES, 'sha256': actual}


def prepare(source=None, destination=None):
    source = Path(source) if source else ROOT/'assets/source'/INTRO_NAME
    destination = Path(destination) if destination else ROOT/'cache/menu'/INTRO_NAME
    verify(source)
    if source.resolve() == destination.resolve():
        return verify(destination)
    destination.parent.mkdir(parents=True, exist_ok=True)
    with NamedTemporaryFile(dir=destination.parent, delete=False) as handle:
        temporary = Path(handle.name)
    try:
        shutil.copyfile(source, temporary)
        verify(temporary)
        os.replace(temporary, destination)
    finally:
        temporary.unlink(missing_ok=True)
    return verify(destination)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--source', type=Path)
    parser.add_argument('--destination', type=Path)
    args = parser.parse_args()
    print(json.dumps(prepare(args.source, args.destination)))


if __name__ == '__main__':
    main()
