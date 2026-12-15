#!/usr/bin/env python3
"""Inspect Saturn IP.BIN/ISO data directly from a CHD, without an expanded disc.

Analysis only. Later audio tracks are inventoried, never discarded or converted.
The data view deliberately supports a zero-pregap first MODE1 track only; other
layouts stop explicitly until their track/pregap mapping has been verified.
"""
import argparse
import collections
import ctypes as C
import hashlib
import json
from pathlib import Path
import re
import struct

from chd_iso import Iso, SECTOR, ROOT

SYNC = b'\x00' + b'\xff' * 10 + b'\x00'


def parse_track(text):
    pattern = (r'TRACK:(\d+) TYPE:(\S+) SUBTYPE:(\S+) FRAMES:(\d+) '
               r'PREGAP:(\d+) PGTYPE:(\S+) PGSUB:(\S+) POSTGAP:(\d+)')
    match = re.fullmatch(pattern, text.strip())
    if not match:
        raise ValueError('Unsupported or malformed CHD CD metadata: ' + text)
    values = match.groups()
    row = dict(zip(('track', 'type', 'subtype', 'frames', 'pregap', 'pgtype',
                    'pgsub', 'postgap'), values))
    for key in ('track', 'frames', 'pregap', 'postgap'):
        row[key] = int(row[key])
    if not 1 <= row['track'] <= 99 or row['frames'] <= 0:
        raise ValueError('Invalid CHD track extent')
    return row


class RawChd:
    def __init__(self, path):
        self.handle = None
        self.lib = C.CDLL(str(ROOT / 'build/tools/libalpha_chd.so'))
        self.lib.alpha_chd_open.argtypes = [C.c_char_p, C.POINTER(C.c_int)]
        self.lib.alpha_chd_open.restype = C.c_void_p
        self.lib.alpha_chd_info.argtypes = [C.c_void_p, C.POINTER(C.c_uint64),
                                          C.POINTER(C.c_uint32), C.POINTER(C.c_uint32)]
        self.lib.alpha_chd_metadata.argtypes = [C.c_void_p, C.c_uint, C.c_void_p, C.c_uint]
        self.lib.chd_read.argtypes = [C.c_void_p, C.c_uint32, C.c_void_p]
        self.lib.chd_close.argtypes = [C.c_void_p]
        self.lib.chd_error_string.argtypes = [C.c_int]
        self.lib.chd_error_string.restype = C.c_char_p
        status = C.c_int()
        self.handle = self.lib.alpha_chd_open(str(path).encode(), C.byref(status))
        if not self.handle:
            raise ValueError('CHD open: ' + self.lib.chd_error_string(status.value).decode())
        try:
            logical, hunk, unit = C.c_uint64(), C.c_uint32(), C.c_uint32()
            self.lib.alpha_chd_info(self.handle, C.byref(logical), C.byref(hunk), C.byref(unit))
            self.logical, self.hunk, self.unit = logical.value, hunk.value, unit.value
            if self.unit != 2448 or not 0 < self.hunk <= 16 * 1024 * 1024 or not self.logical:
                raise ValueError('Expected CD CHD with 2448-byte units and bounded hunks')
            self.metadata = []
            for index in range(100):
                buf = C.create_string_buffer(512)
                if self.lib.alpha_chd_metadata(self.handle, index, buf, len(buf)):
                    break
                self.metadata.append(buf.value.decode('ascii'))
            if not 1 <= len(self.metadata) <= 99:
                raise ValueError('Expected CHD CHT2 track metadata')
            self.cache = collections.OrderedDict()
        except BaseException:
            self.close()
            raise

    def raw(self, offset, size):
        if offset < 0 or size < 0 or offset > self.logical or size > self.logical - offset:
            raise ValueError('Read outside CHD logical extent')
        out = bytearray()
        while size:
            index, local = divmod(offset, self.hunk)
            if index not in self.cache:
                buf = C.create_string_buffer(self.hunk)
                status = self.lib.chd_read(self.handle, index, buf)
                if status:
                    raise ValueError('CHD read: ' + self.lib.chd_error_string(status).decode())
                self.cache[index] = buf.raw
                if len(self.cache) > max(1, (8 * 1024 * 1024) // self.hunk):
                    self.cache.popitem(last=False)
            self.cache.move_to_end(index)
            count = min(size, self.hunk - local)
            out.extend(self.cache[index][local:local + count])
            offset += count
            size -= count
        return bytes(out)

    def close(self):
        if self.handle:
            self.lib.chd_close(self.handle)
            self.handle = None


class DataTrackView:
    def __init__(self, raw):
        self.raw_chd = raw
        self.tracks = [parse_track(x) for x in raw.metadata]
        if [t['track'] for t in self.tracks] != list(range(1, len(self.tracks) + 1)):
            raise ValueError('Nonconsecutive CHD track numbers')
        first = self.tracks[0]
        if first['type'] not in ('MODE1', 'MODE1_RAW') or first['pregap']:
            raise ValueError('Needs verified zero-pregap first MODE1 data track')
        if first['frames'] * raw.unit > raw.logical:
            raise ValueError('First track extends beyond CHD')
        self.disc_frames = sum(t['frames'] for t in self.tracks)
        self.offset = 16 if first['type'] == 'MODE1_RAW' else 0
        self.size = first['frames'] * SECTOR
        self.position = 0

    def seek(self, position):
        if not 0 <= position <= self.size:
            raise ValueError('Seek outside first data track')
        self.position = position

    def read(self, count):
        if count < 0:
            raise ValueError('Negative read size')
        count = min(count, self.size - self.position)
        out = bytearray()
        while count:
            sector, local = divmod(self.position, SECTOR)
            raw_offset = sector * self.raw_chd.unit
            if self.offset:
                header = self.raw_chd.raw(raw_offset, 16)
                if header[:12] != SYNC or header[15] != 1:
                    raise ValueError('Invalid raw MODE1 sector header')
            size = min(count, SECTOR - local)
            out.extend(self.raw_chd.raw(raw_offset + self.offset + local, size))
            count -= size
            self.position += size
        return bytes(out)


class SaturnIso(Iso):
    def __init__(self, raw):
        self.fp = DataTrackView(raw)
        self.size = self.fp.size
        self.entries, self.visited = [], set()
        pvd = self.read(16 * SECTOR, SECTOR)
        if pvd[:7] != b'\x01CD001\x01':
            raise ValueError('ISO9660 PVD not found')
        if (struct.unpack_from('<H', pvd, 128)[0] != SECTOR or
                struct.unpack_from('>H', pvd, 130)[0] != SECTOR):
            raise ValueError('Invalid ISO sector size')
        sectors = struct.unpack_from('<I', pvd, 80)[0]
        if sectors != struct.unpack_from('>I', pvd, 84)[0] or not 16 < sectors <= self.fp.disc_frames:
            raise ValueError('Invalid ISO volume extent')
        # A Saturn ISO's declared extent can include later CD audio tracks.
        # Permit their directory entries while keeping data reads inside track 1.
        self.size = sectors * SECTOR
        self.volume = pvd[40:72].decode('ascii').rstrip()
        root_lba, root_size = struct.unpack_from('<I', pvd, 158)[0], struct.unpack_from('<I', pvd, 166)[0]
        if root_lba != struct.unpack_from('>I', pvd, 162)[0] or root_size != struct.unpack_from('>I', pvd, 170)[0]:
            raise ValueError('ISO root byte-order copies disagree')
        self.walk(root_lba, root_size, '')
        for entry in self.entries:
            entry['first_data_track_readable'] = entry['lba'] * SECTOR + entry['size'] <= self.fp.size


def parse_ip(data, product='T-1246G'):
    if len(data) < SECTOR or data[:16] != b'SEGA SEGASATURN ':
        raise ValueError('Missing Saturn IP.BIN signature')
    fields = {'maker': (0x10, 16), 'product': (0x20, 10), 'version': (0x2a, 6),
              'release_date': (0x30, 8), 'device': (0x38, 8), 'area': (0x40, 10),
              'peripherals': (0x50, 16), 'title': (0x60, 112)}
    result = {k: data[o:o+n].decode('ascii').rstrip(' \0') for k, (o, n) in fields.items()}
    if result['product'] != product:
        raise ValueError('Unexpected Saturn product: ' + result['product'])
    for key, offset in [('ip_size', 0xe0), ('stack_master', 0xe8), ('stack_slave', 0xec),
                        ('first_read_address', 0xf0), ('first_read_size', 0xf4)]:
        result[key] = struct.unpack_from('>I', data, offset)[0]
    result['header_sha256'] = hashlib.sha256(data[:SECTOR]).hexdigest()
    return result


def inspect(path):
    raw = RawChd(path)
    try:
        iso = SaturnIso(raw)
        ip = parse_ip(iso.read(0, SECTOR))
        with path.open('rb') as stream:
            digest = hashlib.file_digest(stream, 'sha256').hexdigest()
        return dict(input_name=path.name, input_bytes=path.stat().st_size,
                    input_sha256=digest,
                    ip=ip, volume=iso.volume, tracks=iso.fp.tracks, files=iso.entries,
                    raw_metadata=raw.metadata, data_view_only=True, expanded_disc_created=False,
                    executable_modules_identified=False, native_game_built=False,
                    native_video_mode=None)
    finally:
        raw.close()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('disc', type=Path)
    parser.add_argument('--report', type=Path, required=True)
    args = parser.parse_args()
    if not args.disc.is_file():
        parser.error('Saturn CHD is missing; no game inventory or build was produced')
    if args.report.resolve() == args.disc.resolve():
        parser.error('Report must not overwrite the input disc')
    result = inspect(args.disc)
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(result, indent=2) + '\n')
    print(json.dumps(result['ip'], indent=2))


if __name__ == '__main__':
    main()
