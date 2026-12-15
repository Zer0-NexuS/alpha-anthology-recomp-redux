#!/usr/bin/env python3
"""Validate the exact owner-supplied Saturn disc and retain bounded code candidates."""
import argparse
import collections
import hashlib
import json
from pathlib import Path

from saturn_disc import ROOT, RawChd, SaturnIso, parse_ip, SECTOR

DISC_SHA = '2d04d5bd5d5b2956a2ab8347285ede18b15146b60bd5e466b2a7203e3092b758'
BIOS_SHA = 'ae4058627bb5db9be6d8d83c6be95a4aa981acc8a89042e517e73317886c8bc2'


def digest(path):
    with path.open('rb') as stream:
        return hashlib.file_digest(stream, 'sha256').hexdigest()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--disc', type=Path, default=ROOT.parent/'upload/Street Fighter Zero 3 (Japan).chd')
    parser.add_argument('--bios', type=Path, default=ROOT/'cache/saturn/bios.bin')
    args = parser.parse_args()
    if digest(args.disc) != DISC_SHA or digest(args.bios) != BIOS_SHA:
        raise ValueError('Saturn input identity differs from the verified owner files')
    raw = RawChd(args.disc)
    try:
        iso = SaturnIso(raw)
        ip = parse_ip(iso.read(0, SECTOR))
        if ip['ip_size'] > 65536 or ip['ip_size'] < SECTOR:
            raise ValueError('Unexpected IP load size')
        out = ROOT/'cache/saturn/zero3'
        out.mkdir(parents=True, exist_ok=True)
        records = []
        groups = collections.defaultdict(lambda: dict(files=0, bytes=0))
        for entry in iso.entries:
            if entry['directory']:
                continue
            suffix = Path(entry['path']).suffix
            groups[suffix]['files'] += 1
            groups[suffix]['bytes'] += entry['size']
            if entry['path'] != '/1STREAD.PRG' and suffix not in ('.Z', '.CRT'):
                continue
            data = iso.read(entry['lba']*SECTOR, entry['size'])
            path = out/entry['path'].lstrip('/')
            path.write_bytes(data)
            records.append(dict(path=path.relative_to(ROOT).as_posix(), disc_path=entry['path'],
                                bytes=len(data), sha256=hashlib.sha256(data).hexdigest(),
                                header=data[:32].hex()))
        data = iso.read(0, ip['ip_size'])
        (out/'IP.BIN').write_bytes(data)
        records.append(dict(path='cache/saturn/zero3/IP.BIN',disc_path='IP sectors',bytes=len(data),
                            sha256=hashlib.sha256(data).hexdigest()))
        report = dict(disc_sha256=DISC_SHA,bios_sha256=BIOS_SHA,ip=ip,file_groups=dict(groups),
                      files=records,classification='Extension-based candidates; executable roles require tracing',
                      z_extension_does_not_imply_compression=True,native_game_built=False)
        (ROOT/'evidence/saturn_module_candidates.json').write_text(json.dumps(report,indent=2)+'\n')
        print(json.dumps(dict(files_retained=len(records),bytes_retained=sum(r['bytes'] for r in records),
                              product=ip['product'],title=ip['title'],native_game_built=False),indent=2))
    finally:
        raw.close()


if __name__=='__main__':main()
